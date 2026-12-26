#include "ModelInspection.hpp"
#include "TriangleMesh.hpp"
#undef PI

#include <CGAL/Exact_predicates_exact_constructions_kernel.h>
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Intersections_3/Triangle_3_Triangle_3.h>
#include <CGAL/Kernel/global_functions_3.h>
#include <CGAL/Polygon_mesh_processing/self_intersections.h>
#include <CGAL/Polygon_mesh_processing/polygon_soup_to_polygon_mesh.h>
#include <CGAL/Polygon_mesh_processing/orientation.h>
#include <CGAL/Polygon_mesh_processing/measure.h>
#include <CGAL/Side_of_triangle_mesh.h>
#include <CGAL/Surface_mesh.h>
#include <CGAL/boost/graph/helpers.h>
#include <CGAL/number_utils.h>
#include <variant>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace Slic3r {
namespace {
using json                             = nlohmann::json;
using Kernel                           = CGAL::Exact_predicates_exact_constructions_kernel;
using ExactPoint                       = Kernel::Point_3;
using Face                             = std::array<std::size_t, 3>;
using Edge                             = std::array<std::size_t, 2>;
using FacePair                         = std::array<std::size_t, 2>;
using XYZ                              = std::array<double, 3>;
using IntersectionPairs                = std::vector<std::pair<std::size_t, std::size_t>>;
constexpr double SMALL_COMPONENT_RATIO = 0.01;

// Ported from the local mesh-inspector demo, without its parser/server/renderer.
// Keep count semantics and CGAL preconditions aligned; see doc/model-check-workflow.md.
struct Mesh
{
    const ModelInspectionOptions& options;
    std::vector<ExactPoint>       points;
    std::vector<XYZ>              coordinates;
    std::vector<Face>             faces;
    std::map<XYZ, std::size_t>    point_index;

    std::size_t add_point(const XYZ& xyz)
    {
        for (double value : xyz)
            if (!std::isfinite(value))
                throw std::runtime_error("Non-finite model vertex.");
        const auto found = point_index.find(xyz);
        if (found != point_index.end())
            return found->second;
        if (points.size() >= options.max_vertices)
            throw ModelInspectionLimitError("Model inspection vertex limit exceeded.");
        const auto id = points.size();
        point_index.emplace(xyz, id);
        coordinates.push_back(xyz);
        points.emplace_back(xyz[0], xyz[1], xyz[2]);
        return id;
    }
};

void validate_mesh(const TriangleMesh& mesh)
{
    for (const auto& vertex : mesh.its.vertices)
        if (!vertex.allFinite())
            throw std::runtime_error("Non-finite model vertex.");
    for (const auto& face : mesh.its.indices)
        for (int i = 0; i < 3; ++i)
            if (face[i] < 0 || std::size_t(face[i]) >= mesh.its.vertices.size())
                throw std::runtime_error("Invalid model triangle index.");
}

// Flat sorted arrays count edge/face defects. Keep the exact coordinate mapping
// for conditional existence checks without welding or editing the source.
json inspect_basic_topology(const indexed_triangle_set& mesh, std::vector<int>& canonical)
{
    using PredicateKernel = CGAL::Exact_predicates_inexact_constructions_kernel;
    struct EdgeUse
    {
        int  a, b;
        bool forward;
    };
    struct FaceUse
    {
        std::array<int, 3> vertices;
        int                winding;
    };

    // Coordinate equality, without a welding tolerance, also covers OBJ seams
    // and distinct source indices at the same position.
    std::vector<int> order(mesh.vertices.size());
    canonical.resize(mesh.vertices.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        const auto& x = mesh.vertices[a];
        const auto& y = mesh.vertices[b];
        return std::tie(x.x(), x.y(), x.z()) < std::tie(y.x(), y.y(), y.z());
    });
    int representative = -1;
    for (int index : order) {
        if (representative < 0 || mesh.vertices[index] != mesh.vertices[representative])
            representative = index;
        canonical[index] = representative;
    }
    std::vector<int>().swap(order);

    std::vector<EdgeUse> edges;
    std::vector<FaceUse> faces;
    edges.reserve(mesh.indices.size() * 3);
    faces.reserve(mesh.indices.size());
    std::size_t degenerate = 0;
    for (const auto& face : mesh.indices) {
        std::array<int, 3> ids{canonical[face[0]], canonical[face[1]], canonical[face[2]]};
        const auto         point = [&](int id) {
            const auto& v = mesh.vertices[id];
            return PredicateKernel::Point_3(v.x(), v.y(), v.z());
        };
        // Filtered exact predicate: a very narrow valid triangle is not zero area.
        const bool flat     = CGAL::collinear(point(face[0]), point(face[1]), point(face[2]));
        const bool reversed = (ids[0] > ids[1]) ^ (ids[0] > ids[2]) ^ (ids[1] > ids[2]);
        auto       sorted   = ids;
        std::sort(sorted.begin(), sorted.end());
        faces.push_back({sorted, flat ? 0 : reversed ? 2 : 1});
        if (flat) {
            ++degenerate;
            continue;
        }
        for (int i = 0; i < 3; ++i) {
            const int a = ids[i], b = ids[(i + 1) % 3];
            edges.push_back({std::min(a, b), std::max(a, b), a < b});
        }
    }
    std::sort(faces.begin(), faces.end(), [](const FaceUse& a, const FaceUse& b) { return a.vertices < b.vertices; });
    std::size_t duplicate = 0, same_winding_extra_faces = 0, opposite_winding_groups = 0;
    for (std::size_t i = 0, j; i < faces.size(); i = j) {
        std::array<std::size_t, 3> windings{};
        for (j = i; j < faces.size() && faces[j].vertices == faces[i].vertices; ++j)
            ++windings[faces[j].winding];
        if (j - i > 1)
            ++duplicate;
        // Winding has no meaning for zero-area faces; these are counted above.
        for (int winding : {1, 2})
            if (windings[winding] > 1)
                same_winding_extra_faces += windings[winding] - 1;
        if (windings[1] && windings[2])
            ++opposite_winding_groups;
    }
    std::vector<FaceUse>().swap(faces);
    std::sort(edges.begin(), edges.end(), [](const EdgeUse& a, const EdgeUse& b) { return std::tie(a.a, a.b) < std::tie(b.a, b.b); });
    std::size_t boundary = 0, nonmanifold = 0, orientation = 0;
    for (std::size_t i = 0, j; i < edges.size(); i = j) {
        for (j = i + 1; j < edges.size() && edges[j].a == edges[i].a && edges[j].b == edges[i].b; ++j) {}
        if (j - i == 1)
            ++boundary;
        else if (j - i > 2)
            ++nonmanifold;
        else if (edges[i].forward == edges[i + 1].forward)
            ++orientation;
    }
    return {{"boundary", {{"count", boundary}, {"complete", true}}},
            {"nonmanifold_edge", {{"count", nonmanifold}, {"complete", true}}},
            {"orientation", {{"count", orientation}, {"complete", true}}},
            {"degenerate", {{"count", degenerate}, {"complete", true}}},
            {"duplicate",
             {{"count", duplicate},
              {"complete", true},
              {"same_winding_extra_faces", same_winding_extra_faces},
              {"opposite_winding_groups", opposite_winding_groups}}}};
}

// Called only after the five edge/face checks pass. At that point, a rejected
// polygon soup proves a nonmanifold vertex; no face has been filtered out.
void inspect_basic_existence(const indexed_triangle_set& mesh, const std::vector<int>& canonical, json& issues)
{
    using PredicateKernel = CGAL::Exact_predicates_inexact_constructions_kernel;
    const auto result = [](bool found) -> json {
        return {{"count", found ? 1 : 0}, {"complete", !found}, {"count_is_lower_bound", found}, {"method", "existence"}};
    };
    std::vector<Face> faces;
    faces.reserve(mesh.indices.size());
    for (const auto& face : mesh.indices)
        faces.push_back({std::size_t(canonical[face[0]]), std::size_t(canonical[face[1]]), std::size_t(canonical[face[2]])});
    const bool nonmanifold = !CGAL::Polygon_mesh_processing::is_polygon_soup_a_polygon_mesh(faces);
    issues["nonmanifold_vertex"] = result(nonmanifold);
    if (nonmanifold)
        return;

    std::vector<PredicateKernel::Point_3> points;
    points.reserve(mesh.vertices.size());
    for (const auto& vertex : mesh.vertices)
        points.emplace_back(vertex.x(), vertex.y(), vertex.z());
    // CGAL throws internally at the first hit. Negative results search the
    // whole soup; unlike a Surface_mesh conversion this cannot discard faces.
    issues["self_intersection"] = result(CGAL::Polygon_mesh_processing::does_triangle_soup_self_intersect(points, faces));
}

struct IntersectionGeometry
{
    std::string      kind;
    std::vector<XYZ> points;
};

Kernel::Triangle_3 exact_triangle(const Mesh& mesh, const Face& face)
{
    return {mesh.points[face[0]], mesh.points[face[1]], mesh.points[face[2]]};
}

std::vector<std::size_t> shared_vertices(const Face& first, const Face& second)
{
    std::vector<std::size_t> vertices;
    vertices.reserve(3);
    for (std::size_t lhs : first)
        for (std::size_t rhs : second)
            if (lhs == rhs) {
                vertices.push_back(lhs);
                break;
            }
    return vertices;
}

bool is_shared_vertex_point(const Mesh& mesh, const std::vector<std::size_t>& shared, const ExactPoint& point)
{
    return std::any_of(shared.begin(), shared.end(), [&mesh, &point](std::size_t vertex) { return mesh.points[vertex] == point; });
}

bool has_strict_triangle_intersection(const Mesh& mesh, const Face& first, const Face& second)
{
    const auto shared = shared_vertices(first, second);
    const auto result = CGAL::intersection(exact_triangle(mesh, first), exact_triangle(mesh, second));
    if (!result)
        return false;
    if (shared.empty())
        return true;
    if (shared.size() == 3)
        return false; // Exact duplicate/opposite faces are reported by the duplicate check.
    if (const auto* point = std::get_if<ExactPoint>(&*result))
        return !is_shared_vertex_point(mesh, shared, *point);
    if (const auto* segment = std::get_if<Kernel::Segment_3>(&*result))
        return !is_shared_vertex_point(mesh, shared, segment->source()) || !is_shared_vertex_point(mesh, shared, segment->target());
    return true;
}

struct TriangleBounds
{
    std::size_t face;
    XYZ         min;
    XYZ         max;
};

bool bounds_overlap(const TriangleBounds& first, const TriangleBounds& second)
{
    for (std::size_t axis = 0; axis < 3; ++axis)
        if (first.max[axis] < second.min[axis] || second.max[axis] < first.min[axis])
            return false;
    return true;
}

bool collect_surface_mesh_self_intersections(const Mesh&              mesh,
                                             const std::vector<Face>& faces,
                                             std::size_t              limit,
                                             IntersectionPairs&       intersections)
{
    using Surface = CGAL::Surface_mesh<ExactPoint>;
    Surface                            surface;
    std::vector<Surface::Vertex_index> vertices;
    vertices.reserve(mesh.points.size());
    for (const ExactPoint& point : mesh.points)
        vertices.push_back(surface.add_vertex(point));

    auto face_ids = surface.add_property_map<Surface::Face_index, std::size_t>("f:source_id", 0).first;
    for (std::size_t face_id = 0; face_id < faces.size(); ++face_id) {
        const Face& face  = faces[face_id];
        const auto  added = surface.add_face(vertices[face[0]], vertices[face[1]], vertices[face[2]]);
        if (added == Surface::null_face()) {
            intersections.clear();
            return false;
        }
        face_ids[added] = face_id;
    }

    std::vector<std::pair<Surface::Face_index, Surface::Face_index>> surface_intersections;
    CGAL::Polygon_mesh_processing::self_intersections<CGAL::Sequential_tag>(surface, std::back_inserter(surface_intersections),
                                                                            CGAL::parameters::maximum_number(limit));
    intersections.reserve(surface_intersections.size());
    for (const auto& pair : surface_intersections)
        intersections.push_back({face_ids[pair.first], face_ids[pair.second]});
    return true;
}

IntersectionPairs collect_triangle_soup_self_intersections(const Mesh& mesh, const std::vector<Face>& faces, std::size_t limit)
{
    IntersectionPairs intersections;
    if (faces.empty() || limit == 0)
        return intersections;
    if (collect_surface_mesh_self_intersections(mesh, faces, limit, intersections))
        return intersections;

    std::vector<TriangleBounds> bounds;
    bounds.reserve(faces.size());
    for (std::size_t face_id = 0; face_id < faces.size(); ++face_id) {
        const Face&    face = faces[face_id];
        TriangleBounds box{face_id, mesh.coordinates[face[0]], mesh.coordinates[face[0]]};
        for (std::size_t corner = 1; corner < 3; ++corner) {
            const XYZ& point = mesh.coordinates[face[corner]];
            for (std::size_t axis = 0; axis < 3; ++axis) {
                box.min[axis] = std::min(box.min[axis], point[axis]);
                box.max[axis] = std::max(box.max[axis], point[axis]);
            }
        }
        bounds.push_back(box);
    }
    std::sort(bounds.begin(), bounds.end(), [](const TriangleBounds& first, const TriangleBounds& second) {
        return first.min[0] < second.min[0] || (first.min[0] == second.min[0] && first.face < second.face);
    });

    for (std::size_t i = 0; i < bounds.size(); ++i) {
        for (std::size_t j = i + 1; j < bounds.size(); ++j) {
            if (bounds[j].min[0] > bounds[i].max[0])
                break;
            if (!bounds_overlap(bounds[i], bounds[j]))
                continue;
            const auto first = bounds[i].face, second = bounds[j].face;
            if (!has_strict_triangle_intersection(mesh, faces[first], faces[second]))
                continue;
            intersections.push_back({first, second});
            if (intersections.size() >= limit)
                return intersections;
        }
    }
    return intersections;
}

IntersectionGeometry intersection_geometry(const Mesh& mesh, const FacePair& pair)
{
    const auto triangle = [&mesh](std::size_t id) { return exact_triangle(mesh, mesh.faces.at(id)); };
    // Construct only the already detected pairs, not another all-pairs search.
    // Keep exact constructions until conversion to display-only coordinates.
    const auto result = CGAL::intersection(triangle(pair[0]), triangle(pair[1]));
    if (!result)
        throw std::runtime_error("CGAL reported a pair without intersection geometry.");
    IntersectionGeometry    geometry;
    std::vector<ExactPoint> points;
    if (const auto* point = std::get_if<ExactPoint>(&*result)) {
        geometry.kind = "point";
        points.push_back(*point);
    } else if (const auto* segment = std::get_if<Kernel::Segment_3>(&*result)) {
        geometry.kind = "segment";
        points        = {segment->source(), segment->target()};
    } else if (const auto* area = std::get_if<Kernel::Triangle_3>(&*result)) {
        geometry.kind = "area";
        points        = {area->vertex(0), area->vertex(1), area->vertex(2)};
    } else if (const auto* polygon = std::get_if<std::vector<ExactPoint>>(&*result)) {
        geometry.kind = "area";
        points        = *polygon; // CGAL supplies cyclic order, not a bag of vertices.
    }
    if (points.empty() || points.size() > 6 || (geometry.kind == "area" && points.size() < 3))
        throw std::runtime_error("Invalid CGAL triangle intersection geometry.");
    for (const ExactPoint& point : points) {
        XYZ xyz{CGAL::to_double(point.x()), CGAL::to_double(point.y()), CGAL::to_double(point.z())};
        for (double value : xyz)
            if (!std::isfinite(value))
                throw std::runtime_error("Intersection coordinates cannot be displayed safely.");
        geometry.points.push_back(xyz);
    }
    return geometry;
}

struct Issue
{
    std::string                       key;
    std::size_t                       count    = 0;
    bool                              complete = true;
    std::vector<std::size_t>          faces;
    std::vector<Edge>                 edges;
    std::vector<std::size_t>          vertices;
    std::vector<FacePair>             pairs;
    std::vector<IntersectionGeometry> pair_geometry;
};

bool strictly_straddles(const Mesh& mesh, const Face& plane, const Face& triangle)
{
    bool positive = false, negative = false;
    for (const auto vertex : triangle) {
        const auto side = CGAL::orientation(mesh.points[plane[0]], mesh.points[plane[1]], mesh.points[plane[2]], mesh.points[vertex]);
        positive        = positive || side == CGAL::POSITIVE;
        negative        = negative || side == CGAL::NEGATIVE;
    }
    return positive && negative;
}

CGAL::Orientation plane_side(const Mesh& mesh, const Face& plane, std::size_t vertex)
{
    return CGAL::orientation(mesh.points[plane[0]], mesh.points[plane[1]], mesh.points[plane[2]], mesh.points[vertex]);
}

bool same_plane(const Mesh& mesh, const Face& a, const Face& b)
{
    return std::all_of(b.begin(), b.end(), [&](std::size_t vertex) { return plane_side(mesh, a, vertex) == CGAL::COPLANAR; });
}

std::optional<Edge> edge_in_plane(const Mesh& mesh, const Face& triangle, const Face& plane)
{
    for (std::size_t i = 0; i < 3; ++i)
        if (plane_side(mesh, plane, triangle[i]) == CGAL::COPLANAR && plane_side(mesh, plane, triangle[(i + 1) % 3]) == CGAL::COPLANAR &&
            plane_side(mesh, plane, triangle[(i + 2) % 3]) != CGAL::COPLANAR)
            return Edge{std::min(triangle[i], triangle[(i + 1) % 3]), std::max(triangle[i], triangle[(i + 1) % 3])};
    return std::nullopt;
}

bool opposite_off_edge_sides(const Mesh& mesh, const Face& a, const Face& b, const Face& plane, const Edge& edge)
{
    const auto side = [&](const Face& face) {
        for (const auto vertex : face)
            if (vertex != edge[0] && vertex != edge[1])
                return plane_side(mesh, plane, vertex);
        return CGAL::COPLANAR;
    };
    const auto first = side(a), second = side(b);
    return first != CGAL::COPLANAR && second != CGAL::COPLANAR && first != second;
}

json classify_proper_crossings(const Mesh& mesh, const Issue& intersections)
{
    const auto started = std::chrono::steady_clock::now();
    json       result  = {{"schema_version", 2},
                          {"status", intersections.complete ? "completed" : "incomplete"},
                          {"detected", false},
                          {"pairs_checked", std::size_t(0)},
                          // This is the retained pair count, not an exact total when
                          // the existing self-intersection search reached its cap.
                          {"total_pairs", intersections.pairs.size()},
                          {"search_complete", intersections.complete},
                          {"classification_scope", "triangle_interiors_and_coplanar_edge_patches"},
                          {"classification_complete", intersections.complete},
                          {"budget_exhausted", false},
                          {"neighborhood",
                           {{"candidate_limit", mesh.options.max_crossing_neighborhood_candidates},
                            {"face_limit", mesh.options.max_crossing_neighborhood_faces},
                            {"candidates", std::size_t(0)},
                            {"faces_scanned", std::size_t(0)},
                            {"reason", "not_required"}}},
                          {"witness", nullptr}};
    const auto finish  = [&]() {
        result["elapsed_ms"] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        return result;
    };
    const auto stop_at_budget = [&](const char* reason) {
        result["status"]                  = "incomplete";
        result["classification_complete"] = false;
        result["budget_exhausted"]        = true;
        result["neighborhood"]["reason"]  = reason;
        return finish();
    };
    const auto triangle = [&](std::size_t id) {
        const auto& face = mesh.faces[id];
        return Kernel::Triangle_3(mesh.points[face[0]], mesh.points[face[1]], mesh.points[face[2]]);
    };
    const auto set_witness = [&](const FacePair& pair, const Kernel::Segment_3& segment, const char* kind, const char* source,
                                 const std::array<std::vector<std::size_t>, 2>& support) {
        std::array<XYZ, 2> coordinates;
        for (std::size_t end = 0; end < coordinates.size(); ++end) {
            const auto& point = segment.vertex(int(end));
            coordinates[end]  = {CGAL::to_double(point.x()), CGAL::to_double(point.y()), CGAL::to_double(point.z())};
            for (const double value : coordinates[end])
                if (!std::isfinite(value))
                    throw std::runtime_error("Intersection coordinates cannot be displayed safely.");
        }
        result["detected"]                = true;
        result["status"]                  = "completed"; // Existence, not a complete pair census.
        result["classification_complete"] = true;
        result["witness"] = {{"kind", kind}, {"source", source}, {"faces", pair}, {"support_faces", support}, {"segment", coordinates}};
    };
    std::size_t checked = 0;
    for (const auto& pair : intersections.pairs) {
        ++checked;
        const auto& a = mesh.faces[pair[0]];
        const auto& b = mesh.faces[pair[1]];
        // Both sides must strictly cross the other triangle's plane. This
        // excludes coplanar overlap and point/edge contacts without a numeric
        // tolerance. The pair search already excluded degenerate triangles.
        if (!strictly_straddles(mesh, a, b) || !strictly_straddles(mesh, b, a))
            continue;
        const auto intersection = CGAL::intersection(triangle(pair[0]), triangle(pair[1]));
        if (!intersection)
            throw std::runtime_error("CGAL reported a pair without intersection geometry.");
        const auto* segment = std::get_if<Kernel::Segment_3>(&*intersection);
        if (!segment || segment->source() == segment->target())
            continue;
        set_witness(pair, *segment, "triangle_interiors", "intersection_pair", {{{pair[0]}, {pair[1]}}});
        result["pairs_checked"] = checked;
        return finish();
    }
    result["pairs_checked"] = checked;
    // Do not use a truncated pair set to claim complete neighborhood coverage.
    if (!intersections.complete)
        return finish();

    struct EdgeCandidate
    {
        FacePair                           faces;
        Kernel::Segment_3                  segment;
        std::array<bool, 2>                strict;
        std::array<std::optional<Edge>, 2> edges;
    };
    std::vector<EdgeCandidate> candidates;
    // Retain only queried edges, not the original full topology maps released
    // before CGAL's intersection search. Three IDs suffice to reject >2 uses.
    std::map<Edge, std::vector<std::size_t>> adjacency;
    const auto                               candidate_limit = mesh.options.max_crossing_neighborhood_candidates;
    for (const auto& pair : intersections.pairs) {
        const auto&               a = mesh.faces[pair[0]];
        const auto&               b = mesh.faces[pair[1]];
        const std::array<bool, 2> strict{strictly_straddles(mesh, b, a), strictly_straddles(mesh, a, b)};
        // At least one original triangle must cross the other's plane through
        // its interior. Assembling BOTH sides from coplanar edge neighbors can
        // mistake differently triangulated, edge-touching solids for crossings.
        if (strict[0] == strict[1])
            continue;
        const std::array<std::optional<Edge>, 2> edges{strict[0] ? std::nullopt : edge_in_plane(mesh, a, b),
                                                       strict[1] ? std::nullopt : edge_in_plane(mesh, b, a)};
        if ((!strict[0] && !edges[0]) || (!strict[1] && !edges[1]))
            continue; // Coplanarity and vertex-only contact cannot prove crossing.
        const auto intersection = CGAL::intersection(triangle(pair[0]), triangle(pair[1]));
        if (!intersection)
            throw std::runtime_error("CGAL reported a pair without intersection geometry.");
        const auto* segment = std::get_if<Kernel::Segment_3>(&*intersection);
        if (!segment || segment->source() == segment->target())
            continue;
        if (candidates.size() >= candidate_limit)
            return stop_at_budget("candidate_limit");
        candidates.push_back({pair, *segment, strict, edges});
        for (const auto& edge : edges)
            if (edge)
                adjacency.emplace(*edge, std::vector<std::size_t>{});
        result["neighborhood"]["candidates"] = candidates.size();
        if (adjacency.size() > candidate_limit)
            return stop_at_budget("candidate_limit");
    }
    result["neighborhood"]["candidates"] = std::max(candidates.size(), adjacency.size());
    if (adjacency.empty())
        return finish();
    if (mesh.faces.size() > mesh.options.max_crossing_neighborhood_faces)
        return stop_at_budget("face_limit");
    for (std::size_t id = 0; id < mesh.faces.size(); ++id) {
        const auto& face = mesh.faces[id];
        for (std::size_t i = 0; i < 3; ++i) {
            const Edge edge{std::min(face[i], face[(i + 1) % 3]), std::max(face[i], face[(i + 1) % 3])};
            const auto found = adjacency.find(edge);
            if (found != adjacency.end() && found->second.size() < 3 &&
                !CGAL::collinear(mesh.points[face[0]], mesh.points[face[1]], mesh.points[face[2]]))
                found->second.push_back(id);
        }
    }
    result["neighborhood"]["faces_scanned"] = mesh.faces.size();
    result["neighborhood"]["reason"]        = "completed";
    for (const auto& candidate : candidates) {
        std::array<std::vector<std::size_t>, 2> support;
        bool                                    proved = true;
        for (std::size_t side = 0; side < 2; ++side) {
            const auto anchor = candidate.faces[side];
            support[side]     = {anchor};
            if (candidate.strict[side])
                continue;
            const auto&             edge = *candidate.edges[side];
            const auto&             uses = adjacency.at(edge);
            const Kernel::Segment_3 shared_edge(mesh.points[edge[0]], mesh.points[edge[1]]);
            if (uses.size() != 2 || (uses[0] != anchor && uses[1] != anchor) || !shared_edge.has_on(candidate.segment.source()) ||
                !shared_edge.has_on(candidate.segment.target())) {
                proved = false;
                break;
            }
            const auto neighbor = uses[0] == anchor ? uses[1] : uses[0];
            if (!same_plane(mesh, mesh.faces[anchor], mesh.faces[neighbor]) ||
                !opposite_off_edge_sides(mesh, mesh.faces[anchor], mesh.faces[neighbor], mesh.faces[candidate.faces[1 - side]], edge)) {
                proved = false;
                break;
            }
            support[side] = uses;
        }
        for (const auto first : support[0])
            if (std::find(support[1].begin(), support[1].end(), first) != support[1].end())
                proved = false;
        if (proved) {
            set_witness(candidate.faces, candidate.segment, "coplanar_edge_patches", "intersection_pair", support);
            return finish();
        }
    }
    // A shared nonmanifold edge is deliberately not regrouped into artificial
    // sheets: two solids merely touching along an edge can produce that fan.
    return finish();
}

struct Use
{
    std::size_t face;
    bool        forward;
};

std::vector<Issue> inspect(const Mesh& mesh)
{
    std::vector<Issue>                       issues{{"boundary"},   {"nonmanifold_edge"}, {"nonmanifold_vertex"}, {"self_intersection"},
                                                    {"degenerate"}, {"duplicate"},        {"orientation"}};
    std::map<Edge, std::vector<Use>>         edge_uses;
    std::map<Face, std::vector<std::size_t>> same_faces;
    std::vector<std::vector<std::size_t>>    incident(mesh.points.size());
    std::vector<Face>                        valid_faces;
    std::vector<std::size_t>                 valid_ids;
    valid_faces.reserve(mesh.faces.size());
    valid_ids.reserve(mesh.faces.size());
    for (std::size_t i = 0; i < mesh.faces.size(); ++i) {
        const Face& face   = mesh.faces[i];
        Face        sorted = face;
        std::sort(sorted.begin(), sorted.end());
        same_faces[sorted].push_back(i);
        if (CGAL::collinear(mesh.points[face[0]], mesh.points[face[1]], mesh.points[face[2]])) {
            issues[4].faces.push_back(i);
            ++issues[4].count;
            for (std::size_t j = 0; j < 3; ++j) {
                issues[4].edges.push_back({face[j], face[(j + 1) % 3]});
                issues[4].vertices.push_back(face[j]);
            }
            continue;
        }
        valid_faces.push_back(face);
        valid_ids.push_back(i);
        for (std::size_t j = 0; j < 3; ++j) {
            const auto a = face[j], b = face[(j + 1) % 3];
            edge_uses[{std::min(a, b), std::max(a, b)}].push_back({i, a < b});
            incident[a].push_back(i);
        }
    }
    for (const auto& entry : same_faces) {
        if (entry.second.size() < 2)
            continue;
        ++issues[5].count; // Duplicate groups, not all pairs (which grow quadratically).
        issues[5].faces.insert(issues[5].faces.end(), entry.second.begin(), entry.second.end());
    }
    for (const auto& entry : edge_uses) {
        const auto& uses  = entry.second;
        Issue*      issue = nullptr;
        if (uses.size() == 1)
            issue = &issues[0];
        else if (uses.size() > 2)
            issue = &issues[1];
        else if (uses[0].forward == uses[1].forward)
            issue = &issues[6];
        if (issue) {
            ++issue->count;
            issue->edges.push_back(entry.first);
            for (const Use& use : uses)
                issue->faces.push_back(use.face);
        }
    }

    // The link of a manifold vertex is one cycle (interior) or one path
    // (boundary). This checks the unmodified soup, where Surface_mesh could
    // reject faces before we had a chance to diagnose them.
    for (std::size_t vertex = 0; vertex < incident.size(); ++vertex) {
        if (incident[vertex].empty())
            continue;
        std::map<std::size_t, std::vector<std::size_t>> link;
        for (auto face_id : incident[vertex]) {
            const auto& face   = mesh.faces[face_id];
            std::size_t corner = 0;
            while (face[corner] != vertex)
                ++corner;
            const auto a = face[(corner + 1) % 3], b = face[(corner + 2) % 3];
            link[a].push_back(b);
            link[b].push_back(a);
        }
        std::size_t ends = 0;
        bool        bad  = false;
        for (const auto& entry : link) {
            if (entry.second.size() == 1)
                ++ends;
            else if (entry.second.size() != 2)
                bad = true;
        }
        std::set<std::size_t>    visited;
        std::vector<std::size_t> pending{link.begin()->first};
        while (!pending.empty()) {
            const auto next = pending.back();
            pending.pop_back();
            if (!visited.insert(next).second)
                continue;
            for (auto neighbor : link.at(next))
                if (!visited.count(neighbor))
                    pending.push_back(neighbor);
        }
        if (bad || (ends != 0 && ends != 2) || visited.size() != link.size()) {
            ++issues[2].count;
            issues[2].vertices.push_back(vertex);
            issues[2].faces.insert(issues[2].faces.end(), incident[vertex].begin(), incident[vertex].end());
        }
    }

    // Topology diagnostics are complete. Release their large lookup tables
    // before CGAL allocates the self-intersection acceleration structures.
    edge_uses.clear();
    same_faces.clear();
    std::vector<std::vector<std::size_t>>().swap(incident);

    // EPECK uses exact predicates/constructions on the decoded input doubles.
    // Surface_mesh is only used when it can keep every face; otherwise the
    // soup fallback still avoids orientation, hole filling and repair.

    auto intersections = collect_triangle_soup_self_intersections(mesh, valid_faces, std::size_t(mesh.options.max_intersections) + 1);
    issues[3].complete = intersections.size() <= mesh.options.max_intersections;
    if (intersections.size() > mesh.options.max_intersections)
        intersections.resize(mesh.options.max_intersections);
    issues[3].count = intersections.size();
    for (const auto& pair : intersections) {
        const auto first = valid_ids.at(pair.first), second = valid_ids.at(pair.second);
        issues[3].faces.push_back(first);
        issues[3].faces.push_back(second);
        // Preserve the CGAL pairing in ORIGINAL triangle IDs, not the compact
        // valid_faces indices (degenerate triangles were excluded above).
        issues[3].pairs.push_back({std::min(first, second), std::max(first, second)});
    }
    std::sort(issues[3].pairs.begin(), issues[3].pairs.end());
    // Construct AFTER sorting so each geometry stays aligned with its pair.

    const auto geometry_count = std::min(issues[3].pairs.size(), mesh.options.detail_limit);
    issues[3].pair_geometry.reserve(geometry_count);
    for (std::size_t i = 0; i < geometry_count; ++i)
        issues[3].pair_geometry.push_back(intersection_geometry(mesh, issues[3].pairs[i]));
    for (auto& issue : issues) {
        std::sort(issue.faces.begin(), issue.faces.end());
        issue.faces.erase(std::unique(issue.faces.begin(), issue.faces.end()), issue.faces.end());
        std::sort(issue.vertices.begin(), issue.vertices.end());
        issue.vertices.erase(std::unique(issue.vertices.begin(), issue.vertices.end()), issue.vertices.end());
    }
    return issues;
}

struct Component
{
    std::vector<std::size_t> faces;
    std::vector<std::size_t> containers;
    std::set<std::string>    blocked;
    XYZ                      min, max;
    double                   area = 0, area_ratio = -1;
    double                   signed_volume = std::numeric_limits<double>::quiet_NaN();
    bool                     closed = true, small = false, orientation_suspect = false;
    std::string              orientation = "not_checked", expected_orientation = "unknown";
};

struct ComponentRelation
{
    std::size_t              a, b;
    std::string              kind;
    std::vector<std::size_t> intersection_pairs;
};

struct ComponentAnalysis
{
    std::vector<Component>         components;
    std::vector<ComponentRelation> relations;
    bool                           containment_complete   = true;
    bool                           intersections_complete = true;
    bool                           size_complete          = true;
    bool                           limit_reached          = false;
};

ComponentAnalysis inspect_components(const Mesh& mesh, const std::vector<Issue>& issues)
{
    ComponentAnalysis        result;
    std::vector<std::size_t> parent(mesh.faces.size()), rank(mesh.faces.size(), 0);
    std::iota(parent.begin(), parent.end(), 0);
    const auto root = [&](std::size_t id) {
        while (parent[id] != id) {
            parent[id] = parent[parent[id]];
            id         = parent[id];
        }
        return id;
    };
    std::map<Edge, std::vector<std::size_t>> edge_faces;
    for (std::size_t id = 0; id < mesh.faces.size(); ++id) {
        const auto&    face = mesh.faces[id];
        std::set<Edge> unique_edges;
        for (std::size_t j = 0; j < 3; ++j) {
            const auto a = face[j], b = face[(j + 1) % 3];
            if (a != b)
                unique_edges.insert({std::min(a, b), std::max(a, b)});
        }
        for (const auto& edge : unique_edges) {
            auto& uses = edge_faces[edge];
            if (!uses.empty()) {
                auto a = root(uses.front()), b = root(id);
                if (a != b) {
                    if (rank[a] < rank[b])
                        std::swap(a, b);
                    parent[b] = a;
                    if (rank[a] == rank[b])
                        ++rank[a];
                }
            }
            uses.push_back(id);
        }
    }
    std::map<std::size_t, std::size_t> component_ids;
    std::vector<std::size_t>           face_component(mesh.faces.size());
    for (std::size_t id = 0; id < mesh.faces.size(); ++id) {
        const auto leader   = root(id);
        auto       inserted = component_ids.emplace(leader, result.components.size());
        if (inserted.second) {
            Component component;
            component.min = component.max = mesh.coordinates[mesh.faces[id][0]];
            result.components.push_back(std::move(component));
        }
        const auto index   = inserted.first->second;
        face_component[id] = index;
        auto& component    = result.components[index];
        component.faces.push_back(id);
        for (const auto vertex : mesh.faces[id]) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                component.min[axis] = std::min(component.min[axis], mesh.coordinates[vertex][axis]);
                component.max[axis] = std::max(component.max[axis], mesh.coordinates[vertex][axis]);
            }
        }
        const auto&  face    = mesh.faces[id];
        const auto   squared = CGAL::squared_area(mesh.points[face[0]], mesh.points[face[1]], mesh.points[face[2]]);
        const double numeric = CGAL::to_double(squared);
        if (!std::isfinite(numeric) || numeric < 0 || (numeric == 0 && squared != 0))
            component.area = std::numeric_limits<double>::quiet_NaN();
        else
            component.area += std::sqrt(numeric);
    }
    for (const auto& entry : edge_faces) {
        if (entry.second.size() != 2)
            result.components[face_component[entry.second.front()]].closed = false;
    }
    edge_faces.clear(); // Do not retain the second edge index while building CGAL trees.
    // Preserve all original faces, including degenerate/duplicate records. A
    // point-only contact does not merge edge-connected surface components.
    const auto               missing = std::numeric_limits<std::size_t>::max();
    std::vector<std::size_t> vertex_component(mesh.points.size(), missing);
    for (std::size_t id = 0; id < mesh.faces.size(); ++id) {
        const auto current = face_component[id];
        for (const auto vertex : mesh.faces[id]) {
            auto& previous = vertex_component[vertex];
            if (previous != missing && previous != current) {
                result.components[previous].blocked.insert("shared_vertex");
                result.components[current].blocked.insert("shared_vertex");
            } else {
                previous = current;
            }
        }
    }
    for (const auto& issue : issues) {
        if (issue.key == "boundary")
            continue; // Open surfaces can be tested as targets, never containers.
        for (const auto face : issue.faces)
            result.components[face_component[face]].blocked.insert(issue.key);
    }
    const auto& intersections     = issues[3];
    result.intersections_complete = intersections.complete;
    std::map<Edge, std::size_t> crossing_relations;
    for (std::size_t id = 0; id < intersections.pairs.size(); ++id) {
        auto a = face_component[intersections.pairs[id][0]], b = face_component[intersections.pairs[id][1]];
        if (a == b)
            continue;
        if (a > b)
            std::swap(a, b);
        const auto entry = crossing_relations.emplace(Edge{a, b}, result.relations.size());
        if (entry.second)
            result.relations.push_back({a, b, "surface_intersection", {}});
        result.relations[entry.first->second].intersection_pairs.push_back(id);
    }
    double total_area = 0;
    for (auto& component : result.components) {
        if (component.blocked.count("degenerate") || component.blocked.count("duplicate"))
            component.closed = false;
        total_area += component.area;
    }
    result.size_complete = std::isfinite(total_area) && total_area > 0;
    for (auto& component : result.components) {
        if (result.size_complete) {
            component.area_ratio = component.area / total_area;
            component.small      = result.components.size() > 1 && component.area_ratio <= SMALL_COMPONENT_RATIO;
        }
        if (!intersections.complete)
            component.blocked.insert("self_intersection_incomplete");
    }
    result.limit_reached = result.components.size() > mesh.options.max_solid_components;
    if (result.limit_reached) {
        result.containment_complete = false;
        for (auto& component : result.components)
            component.blocked.insert("component_limit");
        return result;
    }
    using Surface = CGAL::Surface_mesh<ExactPoint>;
    for (std::size_t i = 0; i < result.components.size(); ++i) {
        auto& component = result.components[i];
        if (!component.blocked.empty()) {
            result.containment_complete = false;
            continue;
        }
        if (!component.closed)
            continue;
        Surface                                      surface;
        std::map<std::size_t, Surface::Vertex_index> vertices;
        bool                                         converted = true;
        for (const auto face_id : component.faces) {
            std::array<Surface::Vertex_index, 3> triangle;
            for (std::size_t j = 0; j < 3; ++j) {
                const auto vertex_id = mesh.faces[face_id][j];
                auto       entry     = vertices.find(vertex_id);
                if (entry == vertices.end())
                    entry = vertices.emplace(vertex_id, surface.add_vertex(mesh.points[vertex_id])).first;
                triangle[j] = entry->second;
            }
            if (surface.add_face(triangle[0], triangle[1], triangle[2]) == Surface::null_face()) {
                converted = false;
                break;
            }
        }
        if (!converted || !CGAL::is_valid_polygon_mesh(surface) || !CGAL::is_closed(surface) || !CGAL::is_triangle_mesh(surface)) {
            component.blocked.insert("surface_conversion_failed");
            result.containment_complete = false;
            continue;
        }
        // All geometric/topological gates precede these CGAL volume queries.
        const auto volume = CGAL::Polygon_mesh_processing::volume(surface);
        if (volume == 0) {
            component.blocked.insert("zero_volume");
            result.containment_complete = false;
            continue;
        }
        component.signed_volume = CGAL::to_double(volume);
        if (component.signed_volume == 0) // Nonzero exact value underflowed for display.
            component.signed_volume = std::numeric_limits<double>::quiet_NaN();
        component.orientation = CGAL::Polygon_mesh_processing::is_outward_oriented(surface) ? "outward" : "inward";
        CGAL::Side_of_triangle_mesh<Surface, Kernel> side(surface);
        for (std::size_t j = 0; j < result.components.size(); ++j) {
            auto& target = result.components[j];
            if (i == j || !target.blocked.empty())
                continue;
            bool bbox_contains = true;
            for (std::size_t axis = 0; axis < 3; ++axis)
                if (target.min[axis] < component.min[axis] || target.max[axis] > component.max[axis])
                    bbox_contains = false;
            if (!bbox_contains)
                continue; // Broad-phase rejection only, never a positive containment result.
            // A connected surface without intersection or shared-vertex
            // contacts cannot change sides. Query one ORIGINAL vertex only
            // after the complete global triangle-intersection check above.
            const auto position = side(mesh.points[mesh.faces[target.faces.front()][0]]);
            if (position == CGAL::ON_BOUNDED_SIDE) {
                result.relations.push_back({i, j, "contains", {}});
            } else if (position == CGAL::ON_BOUNDARY) {
                result.containment_complete = false;
                target.blocked.insert("ambiguous_contact");
            }
        }
    }
    // Keep partial results only when both participating components retained
    // their preconditions; a late ambiguous contact must not leave stale claims.
    for (auto& component : result.components) {
        component.containers.clear();
        if (!component.blocked.empty()) {
            component.orientation   = "not_checked";
            component.signed_volume = std::numeric_limits<double>::quiet_NaN();
        }
    }
    result.relations.erase(std::remove_if(result.relations.begin(), result.relations.end(),
                                          [&](const auto& relation) {
                                              return relation.kind == "contains" && (!result.components[relation.a].blocked.empty() ||
                                                                                     !result.components[relation.b].blocked.empty());
                                          }),
                           result.relations.end());
    for (const auto& relation : result.relations)
        if (relation.kind == "contains")
            result.components[relation.b].containers.push_back(relation.a);
    // An even/odd shell convention is an explicit interpretation, not proof
    // of design intent. Never classify expected orientation from partial nesting.
    if (result.containment_complete) {
        for (auto& component : result.components) {
            if (component.orientation == "not_checked")
                continue;
            component.expected_orientation = component.containers.size() % 2 ? "inward" : "outward";
            component.orientation_suspect  = component.orientation != component.expected_orientation;
        }
    }
    return result;
}

template<class Range> json sample(const Range& values, std::size_t limit)
{
    json out = json::array();
    for (const auto& value : values) {
        if (out.size() == limit)
            break;
        out.push_back(value);
    }
    return out;
}

json finite_number(double value) { return std::isfinite(value) ? json(value) : json(nullptr); }
} // namespace

nlohmann::json inspect_model_mesh_topology(const TriangleMesh& mesh)
{
    const ModelInspectionOptions limits;
    if (mesh.its.indices.empty())
        throw std::runtime_error("Cannot inspect an empty model.");
    if (mesh.its.indices.size() > limits.max_triangles || mesh.its.vertices.size() > limits.max_vertices)
        throw ModelInspectionLimitError("Model inspection topology limit exceeded.");
    validate_mesh(mesh);
    std::vector<int> canonical;
    return inspect_basic_topology(mesh.its, canonical);
}

nlohmann::json inspect_model_mesh(const TriangleMesh& source, const ModelInspectionOptions& options)
{
    if (source.its.indices.empty())
        throw std::runtime_error("Cannot inspect an empty model.");
    if (source.its.indices.size() > options.max_triangles)
        throw ModelInspectionLimitError("Model inspection triangle limit exceeded.");
    if (options.max_intersections == std::numeric_limits<unsigned>::max())
        throw std::invalid_argument("Intersection limit must allow a sentinel result.");
    validate_mesh(source);
    if (!options.analyze_components) {
        if (source.its.vertices.size() > options.max_vertices)
            throw ModelInspectionLimitError("Model inspection vertex limit exceeded.");
        const auto open_edges = its_num_open_edges(source.its);
        const auto started = std::chrono::steady_clock::now();
        std::vector<int> canonical;
        json issues = inspect_basic_topology(source.its, canonical);
        const auto elapsed_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        issues["boundary"]["geometric_count"] = issues["boundary"]["count"];
        issues["boundary"]["count"] = open_edges;
        issues["boundary"]["method"] = "orca_open_edges";
        bool needs_repair                     = std::any_of(issues.begin(), issues.end(),
                                                            [](const json& issue) { return issue.at("count").get<size_t>() != 0; });
        for (const char* key : {"nonmanifold_vertex", "self_intersection"})
            issues[key] = {{"status", "not_requested"}, {"count", nullptr}, {"complete", false}};
        const auto existence_started = std::chrono::steady_clock::now();
        bool counts_complete = true;
        if (!needs_repair) {
            inspect_basic_existence(source.its, canonical, issues);
            for (const char* key : {"nonmanifold_vertex", "self_intersection"}) {
                const auto& issue = issues.at(key);
                needs_repair |= issue.at("count").is_number() && issue.at("count").get<size_t>() > 0;
                counts_complete &= issue.at("complete").get<bool>();
            }
        }
        const auto existence_ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - existence_started).count();
        return {{"schema_version", 1},
                {"algorithm", "orca_open_edges"},
                {"coordinate_basis", "decoded_orca_mesh"},
                {"triangle_count", source.its.indices.size()},
                {"geometric_vertex_count", nullptr},
                {"detail_limit", 0},
                {"topology_statistics_ms", elapsed_ms},
                {"existence_checks_ms", existence_ms},
                {"issues", std::move(issues)},
                {"inspection_scope", "basic"},
                {"component_analysis", {{"status", "not_requested"}}},
                {"basic_checks_complete", counts_complete},
                {"check_complete", counts_complete},
                {"mesh_status", needs_repair ? "needs_repair" : "passed"},
                {"next_action", needs_repair ? "advanced_repair" : "none"},
                {"printability_verified", false}};
    }
    Mesh mesh{options};
    mesh.faces.reserve(source.its.indices.size());
    // Canonicalize each referenced source vertex once. Preserve first-use order
    // and exact coordinate welding; this is local preparation, not a mesh edit.
    std::vector<std::size_t> canonical_vertices(source.its.vertices.size(), std::numeric_limits<std::size_t>::max());
    for (const auto& face : source.its.indices) {
        Face canonical;
        for (int i = 0; i < 3; ++i) {
            auto& id = canonical_vertices[face[i]];
            if (id == std::numeric_limits<std::size_t>::max()) {
                const auto& v = source.its.vertices[face[i]];
                id            = mesh.add_point({v.x(), v.y(), v.z()});
            }
            canonical[i] = id;
        }
        mesh.faces.push_back(canonical);
    }
    mesh.point_index.clear();
    std::vector<std::size_t>().swap(canonical_vertices);
    const auto issues           = inspect(mesh);
    const auto proper_crossings = options.classify_proper_crossings ? classify_proper_crossings(mesh, issues[3]) : json(nullptr);
    json       report           = {{"schema_version", 1},
                                   {"algorithm", "demo_geometry_v1"},
                                   {"coordinate_basis", "decoded_orca_mesh"},
                                   {"triangle_count", mesh.faces.size()},
                                   {"geometric_vertex_count", mesh.points.size()},
                                   {"detail_limit", options.detail_limit},
                                   {"issues", json::object()}};
    if (options.classify_proper_crossings)
        report["proper_crossings"] = proper_crossings;
    bool       basic_complete = true, has_issues = false;
    for (const auto& issue : issues) {
        basic_complete       = basic_complete && issue.complete;
        has_issues           = has_issues || issue.count != 0;
        json item            = {{"count", issue.count},
                                {"complete", issue.complete},
                                {"count_is_lower_bound", !issue.complete},
                                {"faces", sample(issue.faces, options.detail_limit)},
                                {"vertices", sample(issue.vertices, options.detail_limit)},
                                {"edges", sample(issue.edges, options.detail_limit)},
                                {"details_truncated", issue.faces.size() > options.detail_limit || issue.edges.size() > options.detail_limit ||
                                                          issue.vertices.size() > options.detail_limit || issue.pairs.size() > options.detail_limit}};
        item["face_samples"] = json::array();
        for (std::size_t i = 0; i < std::min(issue.faces.size(), options.detail_limit); ++i) {
            const auto  id = issue.faces[i];
            const auto& f  = mesh.faces[id];
            item["face_samples"].push_back(
                {{"id", id}, {"points", {mesh.coordinates[f[0]], mesh.coordinates[f[1]], mesh.coordinates[f[2]]}}});
        }
        item["edge_samples"] = json::array();
        for (std::size_t i = 0; i < std::min(issue.edges.size(), options.detail_limit); ++i) {
            const auto& e = issue.edges[i];
            item["edge_samples"].push_back({mesh.coordinates[e[0]], mesh.coordinates[e[1]]});
        }
        if (issue.key == "self_intersection") {
            item["pairs"]         = sample(issue.pairs, options.detail_limit);
            item["pair_geometry"] = json::array();
            for (const auto& geometry : issue.pair_geometry)
                item["pair_geometry"].push_back({{"kind", geometry.kind}, {"points", geometry.points}});
        }
        report["issues"][issue.key] = std::move(item);
    }
    const auto  components   = inspect_components(mesh, issues);
    json        supplemental = {{"containment_complete", components.containment_complete},
                                {"intersections_complete", components.intersections_complete},
                                {"size_complete", components.size_complete},
                                {"limit_reached", components.limit_reached},
                                {"max_solid_components", options.max_solid_components},
                                {"small_area_ratio", SMALL_COMPONENT_RATIO},
                                {"component_count", components.components.size()},
                                {"components", json::array()},
                                {"relations", json::array()},
                                {"details_truncated",
                                 components.components.size() > options.detail_limit || components.relations.size() > options.detail_limit}};
    std::size_t small = 0, internal = 0, actual_known = 0, expected_unknown = 0, suspect = 0;
    for (std::size_t id = 0; id < components.components.size(); ++id) {
        const auto& c = components.components[id];
        small += c.small;
        internal += !c.containers.empty();
        actual_known += c.orientation != "not_checked";
        expected_unknown += c.expected_orientation == "unknown";
        suspect += c.orientation_suspect;
        if (id < options.detail_limit)
            supplemental["components"].push_back({{"id", id},
                                                  {"face_count", c.faces.size()},
                                                  {"faces", sample(c.faces, options.detail_limit)},
                                                  {"faces_truncated", c.faces.size() > options.detail_limit},
                                                  {"min", c.min},
                                                  {"max", c.max},
                                                  {"area", finite_number(c.area)},
                                                  {"area_ratio", c.area_ratio < 0 ? json(nullptr) : finite_number(c.area_ratio)},
                                                  {"signed_volume", finite_number(c.signed_volume)},
                                                  {"closed", c.closed},
                                                  {"small", c.small},
                                                  {"orientation", c.orientation},
                                                  {"expected_orientation", c.expected_orientation},
                                                  {"orientation_suspect", c.orientation_suspect},
                                                  {"containers", c.containers},
                                                  {"blocked_by", c.blocked}});
    }
    for (const auto& relation : components.relations) {
        if (supplemental["relations"].size() == options.detail_limit)
            break;
        json visible_pairs = json::array();
        for (const auto id : relation.intersection_pairs)
            if (id < options.detail_limit)
                visible_pairs.push_back(id);
        supplemental["relations"].push_back({{"a", relation.a},
                                             {"b", relation.b},
                                             {"kind", relation.kind},
                                             {"intersection_pairs", visible_pairs},
                                             {"pairs_truncated", relation.intersection_pairs.size() != visible_pairs.size()}});
    }
    supplemental["small_component_candidates"]    = small;
    supplemental["confirmed_internal_components"] = internal;
    supplemental["actual_orientation_known"]      = actual_known;
    supplemental["expected_orientation_unknown"]  = expected_unknown;
    supplemental["orientation_suspect_count"]     = suspect;
    supplemental["orientation_complete"]          = expected_unknown == 0;
    report["component_analysis"]                  = std::move(supplemental);
    // Keep orientation metadata for internal/legacy diagnostic readers, but
    // whole-shell direction is no longer a user-facing check or task gate.
    // Local winding conflicts remain one of the seven geometry checks.
    const bool complete             = basic_complete && components.containment_complete && components.size_complete;
    report["basic_checks_complete"] = basic_complete;
    report["check_complete"]        = complete;
    report["mesh_status"]           = has_issues ? "needs_repair" : (!complete ? "unknown" : "passed");
    report["next_action"]           = has_issues ? "advanced_repair" : (!complete ? "review_structure" : "none");
    report["printability_verified"] = false;
    return report;
}

ModelMeshCleanupPlan plan_model_mesh_cleanup(const TriangleMesh& source)
{
    validate_mesh(source);
    ModelMeshCleanupPlan plan;
    plan.kept_faces.reserve(source.its.indices.size());
    std::set<std::array<XYZ, 3>> seen;
    for (std::size_t id = 0; id < source.its.indices.size(); ++id) {
        const auto&               f = source.its.indices[id];
        std::array<XYZ, 3>        key;
        std::array<ExactPoint, 3> points;
        for (int j = 0; j < 3; ++j) {
            const auto& v = source.its.vertices[f[j]];
            key[j]        = {v.x(), v.y(), v.z()};
            points[j]     = ExactPoint(v.x(), v.y(), v.z());
        }
        if (CGAL::collinear(points[0], points[1], points[2])) {
            ++plan.zero_area_faces;
            continue;
        }
        std::rotate(key.begin(), std::min_element(key.begin(), key.end()), key.end());
        if (!seen.insert(key).second) {
            ++plan.same_winding_duplicates;
            continue;
        }
        plan.kept_faces.push_back(id);
    }
    return plan;
}
} // namespace Slic3r
