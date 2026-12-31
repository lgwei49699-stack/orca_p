#include "RaftGeometry.hpp"

#include "../BoundingBox.hpp"
#include "../ClipperUtils.hpp"
#include "../ExtrusionEntity.hpp"
#include "../Geometry/ConvexHull.hpp"
#include "../PrintConfig.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>

namespace Slic3r {
namespace {

bool different(const ExPolygons& a, const ExPolygons& b) { return !diff_ex(a, b).empty() || !diff_ex(b, a).empty(); }

Polygon cut_strip(const Vec2d& from, const Vec2d& to, double gap)
{
    const Vec2d direction = (to - from).normalized();
    const Vec2d normal(-direction.y(), direction.x());
    const Vec2d a    = from - gap * direction;
    const Vec2d b    = to + gap * direction;
    const Vec2d half = 0.5 * gap * normal;
    return Polygon({Point::new_scale((a - half).x(), (a - half).y()), Point::new_scale((b - half).x(), (b - half).y()),
                    Point::new_scale((b + half).x(), (b + half).y()), Point::new_scale((a + half).x(), (a + half).y())});
}

void radial_cuts(Polygons& cuts, const Vec2d& lo, const Vec2d& hi, double gap)
{
    const Vec2d mid = 0.5 * (lo + hi);
    cuts.push_back(cut_strip(Vec2d(mid.x(), lo.y()), Vec2d(mid.x(), hi.y()), gap));
    cuts.push_back(cut_strip(Vec2d(lo.x(), mid.y()), Vec2d(hi.x(), mid.y()), gap));
    cuts.push_back(cut_strip(lo, hi, gap));
    cuts.push_back(cut_strip(Vec2d(lo.x(), hi.y()), Vec2d(hi.x(), lo.y()), gap));
}

// X-PRINT 5.9.6 classifies each connected outline, not the combined plate
// bounds. Long, wide shapes are first split into strips, then each resulting
// strip gets its own radial centre. Do not extend a strip's diagonals into its
// neighbours or veto cuts because a later wall generator omits a tiny fragment.
ExPolygons chunk_island(const ExPolygon& island, const RaftGeometryOptions& options, size_t& cuts, const std::function<void()>& cancel)
{
    const BoundingBox bounds = get_extents(island);
    const Vec2d       lo = unscale(bounds.min), hi = unscale(bounds.max), size = hi - lo;
    const bool        wide = size.x() > options.chunk_size + 1e-6;
    const bool        tall = size.y() > options.chunk_size + 1e-6;
    if (!wide && !tall)
        return {island};

    const auto radial = [&](const ExPolygon& part) {
        if (cancel)
            cancel();
        const BoundingBox part_bounds = get_extents(part);
        Polygons          masks;
        radial_cuts(masks, unscale(part_bounds.min), unscale(part_bounds.max), options.chunk_gap);
        cuts += masks.size();
        return diff_ex(ExPolygons{part}, union_(masks));
    };
    const double ratio = size.x() / size.y();
    if (wide && tall && ratio >= 0.5 && ratio < 2.)
        return radial(island);

    const bool   along_x = wide && (!tall || ratio >= 2.);
    const size_t axis    = along_x ? 0 : 1;
    // The limit only bounds work for unusually large custom beds/settings.
    const size_t count = size_t(std::min(64., std::ceil(size[axis] / options.chunk_size)));
    const double step  = size[axis] / double(count);
    Polygons     masks;
    // The reference includes the positive end strip: its outer edge is trimmed
    // by half the gap. Retain this measured behaviour for long-strip parity.
    for (size_t i = 1; i <= count; ++i) {
        if (cancel)
            cancel();
        const double position = lo[axis] + double(i) * step;
        masks.push_back(along_x ? cut_strip(Vec2d(position, lo.y()), Vec2d(position, hi.y()), options.chunk_gap) :
                                  cut_strip(Vec2d(lo.x(), position), Vec2d(hi.x(), position), options.chunk_gap));
    }
    cuts += masks.size();
    ExPolygons strips = diff_ex(ExPolygons{island}, union_(masks));
    if (!wide || !tall)
        return strips;
    ExPolygons result;
    for (const ExPolygon& strip : strips) {
        ExPolygons sections = radial(strip);
        result.insert(result.end(), std::make_move_iterator(sections.begin()), std::make_move_iterator(sections.end()));
    }
    return result;
}

} // namespace

Polygons make_raft_outline(Polygons footprint, RaftOutlineType type, const Polygons& contacts)
{
    if (type == RaftOutlineType::Model || footprint.empty())
        return footprint;

    const BoundingBox bounds = get_extents(footprint);
    if (!bounds.defined || bounds.min.x() >= bounds.max.x() || bounds.min.y() >= bounds.max.y())
        return footprint;
    if (type == RaftOutlineType::Rectangle) {
        // A 45-degree cut removes points whose Manhattan distance from the
        // corner is less than the setback. Limit each corner independently
        // so the original contact area stays supported, even on a small part.
        const int64_t x0 = bounds.min.x(), x1 = bounds.max.x(), y0 = bounds.min.y(), y1 = bounds.max.y();
        const int64_t limit   = std::min<int64_t>(scale_(4.), std::min(x1 - x0, y1 - y0) / 8);
        const int64_t initial = contacts.empty() ? limit : 2 * limit;
        int64_t       bl = initial, br = initial, tr = initial, tl = initial;
        for (const Polygon& polygon : contacts.empty() ? footprint : contacts)
            for (const Point& p : polygon.points) {
                const int64_t left = p.x() - x0, right = x1 - p.x(), bottom = p.y() - y0, top = y1 - p.y();
                bl = std::min(bl, left + bottom);
                br = std::min(br, right + bottom);
                tr = std::min(tr, right + top);
                tl = std::min(tl, left + top);
            }
        // Keep half the available diagonal clearance around the contact
        // area. If contacts are unknown, preserve the entire expanded area.
        if (!contacts.empty()) {
            const auto setback = [limit](int64_t distance) { return std::clamp<int64_t>(distance / 2, 0, limit); };
            bl                 = setback(bl);
            br                 = setback(br);
            tr                 = setback(tr);
            tl                 = setback(tl);
        }
        Points corners;
        corners.reserve(8);
        const auto add = [&corners](int64_t x, int64_t y) { corners.emplace_back(coord_t(x), coord_t(y)); };
        add(x0 + bl, y0);
        add(x1 - br, y0);
        if (br > 0)
            add(x1, y0 + br);
        add(x1, y1 - tr);
        if (tr > 0)
            add(x1 - tr, y1);
        add(x0 + tl, y1);
        if (tl > 0)
            add(x0, y1 - tl);
        if (bl > 0)
            add(x0, y0 + bl);
        return {Polygon(std::move(corners))};
    }

    // A plain hull retains every vertex on a round wall. Intersect outward
    // supporting lines instead: the resulting straight sides cannot cut into
    // the footprint as an inscribed polygon simplification could. Adjacent
    // normals have determinant one, so their intersections are exact integers.
    struct Normal
    {
        int64_t x, y;
    };
    static constexpr std::array<Normal, 16> normals{{{1, 0},
                                                     {2, 1},
                                                     {1, 1},
                                                     {1, 2},
                                                     {0, 1},
                                                     {-1, 2},
                                                     {-1, 1},
                                                     {-2, 1},
                                                     {-1, 0},
                                                     {-2, -1},
                                                     {-1, -1},
                                                     {-1, -2},
                                                     {0, -1},
                                                     {1, -2},
                                                     {1, -1},
                                                     {2, -1}}};
    std::array<int64_t, normals.size()>     offsets;
    offsets.fill(std::numeric_limits<int64_t>::lowest());
    for (const Polygon& polygon : footprint)
        for (const Point& point : polygon.points)
            for (size_t i = 0; i < normals.size(); ++i)
                offsets[i] = std::max(offsets[i], normals[i].x * point.x() + normals[i].y * point.y());

    Points corners;
    corners.reserve(normals.size());
    for (size_t i = 0; i < normals.size(); ++i) {
        const size_t j = (i + 1) % normals.size();
        corners.emplace_back(coord_t(offsets[i] * normals[j].y - offsets[j] * normals[i].y),
                             coord_t(normals[i].x * offsets[j] - normals[j].x * offsets[i]));
    }
    // Coincident intersections are common along flat faces.
    return {Geometry::convex_hull(std::move(corners))};
}

ExPolygons smooth_raft_outline(const ExPolygons& areas, double smoothing, double cleanup_width, bool merge_nearby)
{
    ExPolygons outline = union_ex(areas);
    if (smoothing > 0.) {
        if (merge_nearby || outline.size() < 2) {
            outline = closing_ex(outline, scale_(smoothing), jtRound, scale_(RAFT_ARC_TOLERANCE_MM));
        } else {
            // A single object or an overlapping base can still have disconnected
            // feet above it. Round each island without closing the gap between them.
            ExPolygons rounded;
            for (const auto& island : outline)
                append(rounded, closing_ex(ExPolygons{island}, scale_(smoothing), jtRound, scale_(RAFT_ARC_TOLERANCE_MM)));
            rounded = union_ex(rounded);
            if (rounded.size() == outline.size())
                outline = std::move(rounded);
        }
    }
    // Thin-edge cleanup also applies at zero smoothing. Never round the cuts.
    return opening_ex(outline, scale_(cleanup_width), jtRound, scale_(RAFT_ARC_TOLERANCE_MM));
}

RaftGeometryPlan plan_raft_geometry(const std::vector<ExPolygons>& layers,
                                    const std::vector<double>&     phase_insets,
                                    const Polygons&                bed,
                                    const RaftGeometryOptions&     options,
                                    double                         cleanup_width,
                                    const std::function<void()>&   cancel,
                                    const RaftOutlineAdjustment&   adjust_uncut)
{
    RaftGeometryPlan result{layers, std::vector<size_t>(layers.size(), 0), false, {}};
    if (layers.empty() || (!options.segmented && options.smoothing == 0.) || layers.size() != phase_insets.size() ||
        !std::isfinite(cleanup_width) || cleanup_width <= 0. || !std::isfinite(options.smoothing) || options.smoothing < 0. ||
        options.smoothing > 20. ||
        (options.segmented && (!std::isfinite(options.chunk_size) || options.chunk_size < 5. || options.chunk_size > 500. ||
                               !std::isfinite(options.chunk_gap) || options.chunk_gap < 0.1 || options.chunk_gap > 5.)) ||
        std::any_of(phase_insets.begin(), phase_insets.end(), [](double v) { return !std::isfinite(v) || v < 0.; }))
        return result;

    result.uncut_layers.reserve(layers.size());
    for (size_t i = 0; i < layers.size(); ++i) {
        if (cancel)
            cancel();
        ExPolygons outline = smooth_raft_outline(layers[i], options.smoothing, cleanup_width, options.merge_nearby);
        if (phase_insets[i] > 0.)
            outline = offset_ex(outline, -scale_(phase_insets[i]));
        // Smoothing must never fill a printer exclusion, even if it fills a
        // small raft hole. The downstream path clip also includes bead width.
        result.uncut_layers.push_back(intersection_ex(outline, bed));
    }
    // A cut must never be widened or filled by a later smoothing pass.
    // Keep the adjusted parents for fragment and bearing checks as well.
    if (adjust_uncut)
        adjust_uncut(result.uncut_layers);
    ExPolygons base_gaps;
    for (size_t i = 0; i < layers.size(); ++i) {
        if (cancel)
            cancel();
        const ExPolygons& uncut = result.uncut_layers[i];
        if (options.segmented && i == 0) {
            ExPolygons sections;
            for (const ExPolygon& island : uncut) {
                if (cancel)
                    cancel();
                ExPolygons part = chunk_island(island, options, result.layer_cuts[i], cancel);
                sections.insert(sections.end(), std::make_move_iterator(part.begin()), std::make_move_iterator(part.end()));
            }
            result.layers[i] = intersection_ex(sections, bed);
            // Only project material actually removed from this base. Extending
            // a bounding-box cut could slice an unrelated island inside a hole.
            if (layers.size() > 1 && result.layer_cuts[i] > 0)
                base_gaps = diff_ex(uncut, result.layers[i]);
        } else if (!base_gaps.empty() && !intersection_ex(uncut, base_gaps).empty()) {
            // Upper outlines can shrink below the threshold or split into
            // smaller islands. Keep the base cut positions in both cases.
            result.layers[i]     = diff_ex(uncut, base_gaps);
            result.layer_cuts[i] = result.layer_cuts.front();
        } else {
            result.layers[i] = uncut;
        }
        result.changed |= different(layers[i], result.layers[i]);
    }
    return result;
}

RaftPathRegions prepare_raft_path_regions(const ExPolygons&            sections,
                                          const ExPolygons&            uncut_sections,
                                          double                       width,
                                          const std::function<void()>& cancel)
{
    RaftPathRegions result;
    if (!std::isfinite(width) || width <= 0.)
        return result;

    // Keep an extra micron INSIDE the final clip's half-width + 0.001 mm
    // boundary. Repeated close/offset operations at exactly that boundary used
    // to turn continuous sheaths into numerous short clipped segments.
    const double inset        = scale_(0.5 * width + 0.002);
    const double half_width   = scale_(0.5 * width);
    const double scaled_width = scale_(width);
    const auto   is_collapsed = [&](const ExPolygon& p) {
        // Area alone also rejects long, usable narrow strips. The bounding-box
        // diagonal is a conservative upper bound on the whole region's span:
        // only a small remnant contained within one line width is disposable.
        return p.area() < half_width * half_width && get_extents(p).size().cast<double>().squaredNorm() < scaled_width * scaled_width;
    };
    for (const ExPolygon& section : sections) {
        if (cancel)
            cancel();
        ExPolygons   centers         = offset_ex(section, -inset);
        bool         original_island = false;
        const size_t before          = centers.size();
        if (std::any_of(centers.begin(), centers.end(), is_collapsed)) {
            const BoundingBox bounds = get_extents(section);
            for (const ExPolygon& uncut : uncut_sections) {
                if (cancel)
                    cancel();
                if (bounds.contains(get_extents(uncut)) && diff_ex(ExPolygons{uncut}, ExPolygons{section}).empty()) {
                    original_island = true;
                    break;
                }
            }
            if (!original_island)
                centers.erase(std::remove_if(centers.begin(), centers.end(), is_collapsed), centers.end());
        }
        const size_t omitted = before - centers.size();
        result.omitted_regions += omitted;
        if (centers.empty())
            continue;
        // Keep unaffected fill outlines exact. Reconstruct only a section which
        // actually lost a remnant, so an extra opening does not round every
        // corner or remove otherwise valid narrow infill. Intersect per section
        // to preserve cuts, holes and the bed. Walls use centers directly.
        ExPolygons fill = omitted == 0 ?
                              ExPolygons{section} :
                              intersection_ex(offset_ex(centers, inset, jtRound, scale_(RAFT_ARC_TOLERANCE_MM)), ExPolygons{section});
        result.fill_regions.insert(result.fill_regions.end(), std::make_move_iterator(fill.begin()), std::make_move_iterator(fill.end()));
        result.wall_centerlines.insert(result.wall_centerlines.end(), std::make_move_iterator(centers.begin()),
                                       std::make_move_iterator(centers.end()));
    }
    return result;
}

ExPolygons find_unneeded_raft_base_regions(const ExPolygons&            base_regions,
                                           const ExPolygons&            uncut_base_regions,
                                           const ExPolygons&            bearing_regions,
                                           const std::function<void()>& cancel)
{
    if (cancel)
        cancel();
    if (base_regions.empty() || uncut_base_regions.empty() || bearing_regions.empty())
        return {};

    // Projection across base layers deliberately overestimates connectivity:
    // a narrow lower base supporting a wider upper base must not be discarded.
    // Two microns also preserve touching/near-touching sections and bead ends.
    const ExPolygons components = offset_ex(union_ex(base_regions), scale_(0.002));
    const ExPolygons parents    = union_ex(uncut_base_regions);
    const ExPolygons demand     = offset_ex(union_ex(bearing_regions), scale_(0.002));
    ExPolygons       bearing, detached;
    for (const ExPolygon& component : components) {
        if (cancel)
            cancel();
        (intersection_ex(ExPolygons{component}, demand).empty() ? detached : bearing).push_back(component);
    }
    if (bearing.empty())
        return {}; // No proven useful sibling; do not delete an entire source island.

    ExPolygons removed;
    for (const ExPolygon& component : detached) {
        if (cancel)
            cancel();
        for (const ExPolygon& parent : parents) {
            if (cancel)
                cancel();
            if (!get_extents(component).overlap(get_extents(parent)))
                continue;
            // Only a known subset split off a larger parent is eligible. The
            // extra allowance covers the projected beads and the union above.
            if (!diff_ex(ExPolygons{component}, offset_ex(parent, scale_(0.004))).empty())
                continue;
            if (!diff_ex(ExPolygons{parent}, ExPolygons{component}).empty() && !intersection_ex(ExPolygons{parent}, bearing).empty())
                removed.push_back(component);
            break;
        }
    }
    return removed;
}

ExPolygons raft_extrusion_coverage(const std::vector<ExtrusionPath>& paths, const std::function<void()>& cancel)
{
    Polygons beads;
    for (const ExtrusionPath& path : paths) {
        if (cancel)
            cancel();
        if (path.is_force_no_extrusion() || path.mm3_per_mm <= 0. || path.width <= 0. || path.polyline.size() < 2)
            continue;
        polygons_append(beads, offset(path.polyline, float(scale_(0.5 * double(path.width))), jtRound, scale_(RAFT_ARC_TOLERANCE_MM),
                                      ClipperLib::etOpenRound));
    }
    return union_ex(beads);
}

} // namespace Slic3r
