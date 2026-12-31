#include <catch2/catch.hpp>

#include <algorithm>
#include <vector>

#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/LocalesUtils.hpp"

#include <cereal/types/polymorphic.hpp>
#include <cereal/types/string.hpp> 
#include <cereal/types/vector.hpp> 
#include <cereal/archives/binary.hpp>

using namespace Slic3r;

SCENARIO("Generic config validation performs as expected.", "[Config]") {
    GIVEN("A config generated from default options") {
        Slic3r::DynamicPrintConfig config = Slic3r::DynamicPrintConfig::full_print_config();
        WHEN( "outer_wall_line_width is set to 250%, a valid value") {
            config.set_deserialize_strict("outer_wall_line_width", "250%");
            THEN( "The config is read as valid.") {
                REQUIRE(config.validate().empty());
            }
        }
        WHEN( "outer_wall_line_width is set to -10, an invalid value") {
            config.set("outer_wall_line_width", -10);
            THEN( "Validate returns error") {
                REQUIRE(config.validate().count("outer_wall_line_width") == 1);
            }
        }

        WHEN( "wall_loops is set to -10, an invalid value") {
            config.set("wall_loops", -10);
            THEN( "Validate returns error") {
                REQUIRE(config.validate().count("wall_loops") == 1);
            }
        }
    }
}

SCENARIO("Config accessor functions perform as expected.", "[Config]") {
    GIVEN("A config generated from default options") {
        Slic3r::DynamicPrintConfig config = Slic3r::DynamicPrintConfig::full_print_config();
        WHEN("A boolean option is set to a boolean value") {
            REQUIRE_NOTHROW(config.set("gcode_comments", true));
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.opt<ConfigOptionBool>("gcode_comments")->getBool() == true);
            }
        }
        WHEN("A boolean option is set to a string value representing a 0 or 1") {
            CHECK_NOTHROW(config.set_deserialize_strict("gcode_comments", "1"));
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.opt<ConfigOptionBool>("gcode_comments")->getBool() == true);
            }
        }
        WHEN("A boolean option is set to a string value representing something other than 0 or 1") {
            THEN("A BadOptionTypeException exception is thrown.") {
                REQUIRE_THROWS_AS(config.set("gcode_comments", "Z"), BadOptionTypeException);
            }
            AND_THEN("Value is unchanged.") {
                REQUIRE(config.opt<ConfigOptionBool>("gcode_comments")->getBool() == false);
            }
        }
        WHEN("A boolean option is set to an int value") {
            THEN("A BadOptionTypeException exception is thrown.") {
                REQUIRE_THROWS_AS(config.set("gcode_comments", 1), BadOptionTypeException);
            }
        }
        WHEN("A numeric option is set from serialized string") {
            config.set_deserialize_strict("hot_plate_temp", "100");
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.option_throw<ConfigOptionInts>("hot_plate_temp")->get_at(0) == 100);
            }
        }
#if 0
		//FIXME better design accessors for vector elements.
		WHEN("An integer-based option is set through the integer interface") {
            config.set("hot_plate_temp", 100);
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.option_throw<ConfigOptionInts>("hot_plate_temp")->get_at(0) == 100);
            }
        }
#endif
        WHEN("An floating-point option is set through the integer interface") {
            config.set("outer_wall_speed", 10);
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.opt<ConfigOptionFloat>("outer_wall_speed")->getFloat() == 10.0);
            }
        }
        WHEN("A floating-point option is set through the double interface") {
            config.set("outer_wall_speed", 5.5);
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.opt<ConfigOptionFloat>("outer_wall_speed")->getFloat() == 5.5);
            }
        }
        WHEN("An integer-based option is set through the double interface") {
            THEN("A BadOptionTypeException exception is thrown.") {
                REQUIRE_THROWS_AS(config.set("hot_plate_temp", 5.5), BadOptionTypeException);
            }
        }
        WHEN("A numeric option is set to a non-numeric value.") {
            config.set("outer_wall_speed", 42.5);
            THEN("Invalid input throws and preserves the previous value.") {
                REQUIRE_THROWS_AS(config.set_deserialize_strict("outer_wall_speed", "zzzz"), BadOptionValueException);
                REQUIRE(config.opt_float("outer_wall_speed") == 42.5);
            }
        }
        WHEN("A string option is set through the string interface") {
            config.set("machine_end_gcode", "100");
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.opt<ConfigOptionString>("machine_end_gcode")->value == "100");
            }
        }
        WHEN("A string option is set through the integer interface") {
            config.set("machine_end_gcode", 100);
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.opt<ConfigOptionString>("machine_end_gcode")->value == "100");
            }
        }
        WHEN("A string option is set through the double interface") {
            config.set("machine_end_gcode", 100.5);
            THEN("The underlying value is set correctly.") {
                REQUIRE(config.opt<ConfigOptionString>("machine_end_gcode")->value == float_to_string_decimal_point(100.5));
            }
        }
        WHEN("A float or percent is set as a percent through the string interface.") {
            config.set_deserialize_strict("initial_layer_line_width", "100%");
            THEN("Value and percent flag are 100/true") {
                auto tmp = config.opt<ConfigOptionFloatOrPercent>("initial_layer_line_width");
                REQUIRE(tmp != nullptr);
                REQUIRE(tmp->percent == true);
                REQUIRE(tmp->value == 100);
            }
        }
        WHEN("A float or percent is set as a float through the string interface.") {
            config.set_deserialize_strict("initial_layer_line_width", "100");
            THEN("Value and percent flag are 100/false") {
                auto tmp = config.opt<ConfigOptionFloatOrPercent>("initial_layer_line_width");
                REQUIRE(tmp != nullptr);
                REQUIRE(tmp->percent == false);
                REQUIRE(tmp->value == 100);
            }
        }
        WHEN("A float or percent is set as a float through the int interface.") {
            config.set("initial_layer_line_width", 100);
            THEN("Value and percent flag are 100/false") {
                auto tmp = config.opt<ConfigOptionFloatOrPercent>("initial_layer_line_width");
                REQUIRE(tmp != nullptr);
                REQUIRE(tmp->percent == false);
                REQUIRE(tmp->value == 100);
            }
        }
        WHEN("A float or percent is set as a float through the double interface.") {
            config.set("initial_layer_line_width", 100.5);
            THEN("Value and percent flag are 100.5/false") {
                auto tmp = config.opt<ConfigOptionFloatOrPercent>("initial_layer_line_width");
                REQUIRE(tmp != nullptr);
                REQUIRE(tmp->percent == false);
                REQUIRE(tmp->value == 100.5);
            }
        }
        WHEN("An invalid option is requested during set.") {
            THEN("A BadOptionTypeException exception is thrown.") {
                REQUIRE_THROWS_AS(config.set("deadbeef_invalid_option", 1), UnknownOptionException);
                REQUIRE_THROWS_AS(config.set("deadbeef_invalid_option", 1.0), UnknownOptionException);
                REQUIRE_THROWS_AS(config.set("deadbeef_invalid_option", "1"), UnknownOptionException);
                REQUIRE_THROWS_AS(config.set("deadbeef_invalid_option", true), UnknownOptionException);
            }
        }

        WHEN("An invalid option is requested during get.") {
            THEN("A UnknownOptionException exception is thrown.") {
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionString>("deadbeef_invalid_option", false), UnknownOptionException);
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionFloat>("deadbeef_invalid_option", false), UnknownOptionException);
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionInt>("deadbeef_invalid_option", false), UnknownOptionException);
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionBool>("deadbeef_invalid_option", false), UnknownOptionException);
            }
        }
        WHEN("An invalid option is requested during opt.") {
            THEN("A UnknownOptionException exception is thrown.") {
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionString>("deadbeef_invalid_option", false), UnknownOptionException);
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionFloat>("deadbeef_invalid_option", false), UnknownOptionException);
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionInt>("deadbeef_invalid_option", false), UnknownOptionException);
                REQUIRE_THROWS_AS(config.option_throw<ConfigOptionBool>("deadbeef_invalid_option", false), UnknownOptionException);
            }
        }

        WHEN("getX called on an unset option.") {
            THEN("The default is returned.") {
                REQUIRE(config.opt_float("layer_height") == 0.2);
                REQUIRE(config.opt_int("raft_layers") == 0);
                REQUIRE(config.opt_bool("enable_support") == false);
            }
        }

        WHEN("getFloat called on an option that has been set.") {
            config.set("layer_height", 0.5);
            THEN("The set value is returned.") {
                REQUIRE(config.opt_float("layer_height") == 0.5);
            }
        }
    }
}

SCENARIO("CLI boolean options may consume an explicit 0 or 1 value.", "[Config][CLI]") {
    GIVEN("a CLI command with an explicit boolean value") {
        const char* argv[] = {
            "OrcaSlicer",
            "--min-save",
            "1",
            "model.stl"
        };
        DynamicPrintAndCLIConfig config;
        t_config_option_keys input_files;
        t_config_option_keys keys;

        WHEN("the command line is parsed") {
            const bool parsed = config.read_cli(4, argv, &input_files, &keys);

            THEN("the value is assigned to the boolean option instead of being treated as an input file") {
                REQUIRE(parsed);
                REQUIRE(config.opt_bool("min_save"));
                REQUIRE(input_files.size() == 1);
                REQUIRE(input_files.front() == "model.stl");
            }
        }
    }
}

TEST_CASE("Nearby raft merging requires an explicit binary CLI value", "[Config][CLI][Raft]")
{
    const std::vector<std::vector<const char*>> invalid_args = {
        {"orca", "--raft-merge-nearby"},
        {"orca", "--raft-merge-nearby", "model.stl"},
        {"orca", "--raft-merge-nearby", "--slice", "0"},
        {"orca", "--raft-merge-nearby", ""},
        {"orca", "--raft-merge-nearby="},
        {"orca", "--raft-merge-nearby=", "1"},
        {"orca", "--raft-merge-nearby=true"},
        {"orca", "--raft-merge-nearby", "false"},
        {"orca", "--raft-merge-nearby", "2"},
        {"orca", "-raft-merge-nearby=2"},
        {"orca", "--raft-merge-nearby=1", "--raft-merge-nearby=bad"},
    };
    for (const auto& args : invalid_args) {
        CAPTURE(args);
        DynamicPrintAndCLIConfig config;
        t_config_option_keys     inputs;
        REQUIRE_FALSE(config.read_cli(static_cast<int>(args.size()), args.data(), &inputs));
    }

    // A different boolean remains usable as a bare flag. Arguments after -- are literal file names.
    for (const bool enabled : {false, true}) {
        const char*              argv[] = {"orca",       enabled ? "--raft-merge-nearby=1" : "--raft-merge-nearby=0",
                                           "--min-save", "model.stl",
                                           "--",         "--raft-merge-nearby=bad"};
        DynamicPrintAndCLIConfig config;
        t_config_option_keys     inputs;
        REQUIRE(config.read_cli(6, argv, &inputs));
        REQUIRE(config.opt_bool("raft_merge_nearby") == enabled);
        REQUIRE(config.opt_bool("min_save"));
        REQUIRE(inputs.size() == 2);
        REQUIRE(inputs[0] == "model.stl");
        REQUIRE(inputs[1] == "--raft-merge-nearby=bad");
    }
}

SCENARIO("CLI model auto-repair may be explicitly enabled or disabled.", "[Config][CLI]") {
    GIVEN("the STL import repair switch is set to zero") {
        const char* argv[] = {
            "OrcaSlicer",
            "--auto-repair-model",
            "0",
            "model.stl"
        };
        DynamicPrintAndCLIConfig config;
        t_config_option_keys input_files;
        t_config_option_keys keys;

        WHEN("the command line is parsed") {
            const bool parsed = config.read_cli(4, argv, &input_files, &keys);

            THEN("zero disables repair and is not treated as an input file") {
                REQUIRE(parsed);
                REQUIRE_FALSE(config.opt_bool("auto_repair_model"));
                REQUIRE(input_files.size() == 1);
                REQUIRE(input_files.front() == "model.stl");
            }
        }
    }

    GIVEN("the STL import repair switch is set to one") {
        const char* argv[] = {
            "OrcaSlicer",
            "--auto-repair-model",
            "1",
            "model.stl"
        };
        DynamicPrintAndCLIConfig config;
        t_config_option_keys input_files;
        t_config_option_keys keys;

        WHEN("the command line is parsed") {
            const bool parsed = config.read_cli(4, argv, &input_files, &keys);

            THEN("one enables repair and is not treated as an input file") {
                REQUIRE(parsed);
                REQUIRE(config.opt_bool("auto_repair_model"));
                REQUIRE(input_files.size() == 1);
                REQUIRE(input_files.front() == "model.stl");
            }
        }
    }
}

SCENARIO("CLI CGAL repair and generic OBJ export options parse without consuming the input file.", "[Config][CLI]")
{
    const char* argv[] = {"OrcaSlicer", "--repair-model", "cgal", "--export-obj", "--export-multicolor-obj", "painted.obj", "model.obj"};
    DynamicPrintAndCLIConfig config;
    t_config_option_keys     input_files;
    t_config_option_keys     keys;

    const bool parsed = config.read_cli(7, argv, &input_files, &keys);

    REQUIRE(parsed);
    REQUIRE(config.opt_string("repair_model") == "cgal");
    REQUIRE(config.opt_bool("export_obj"));
    REQUIRE(config.opt_string("export_multicolor_obj") == "painted.obj");
    REQUIRE(input_files == t_config_option_keys{"model.obj"});
    REQUIRE(std::find(keys.begin(), keys.end(), "repair_model") != keys.end());
    REQUIRE(std::find(keys.begin(), keys.end(), "export_obj") != keys.end());
    REQUIRE(std::find(keys.begin(), keys.end(), "export_multicolor_obj") != keys.end());
}

SCENARIO("Config ini load/save interface", "[Config]") {
    WHEN("new_from_ini is called") {
		Slic3r::DynamicPrintConfig config;
		std::string path = std::string(TEST_DATA_DIR) + "/test_config/new_from_ini.ini";
		config.load_from_ini(path, ForwardCompatibilitySubstitutionRule::Disable);
        THEN("Config object contains ini file options.") {
			REQUIRE(config.option_throw<ConfigOptionStrings>("filament_colour", false)->values.size() == 1);
			REQUIRE(config.option_throw<ConfigOptionStrings>("filament_colour", false)->values.front() == "#ABCD");
        }
    }
}

SCENARIO("DynamicPrintConfig serialization", "[Config]") {
    WHEN("DynamicPrintConfig is serialized and deserialized") {
        FullPrintConfig full_print_config;
        DynamicPrintConfig cfg;
        cfg.apply(full_print_config, false);

        std::string serialized;
        try {
            std::ostringstream ss;
            cereal::BinaryOutputArchive oarchive(ss);
            oarchive(cfg);
            serialized = ss.str();
        } catch (const std::runtime_error & /* e */) {
            // e.what();
        }

        THEN("Config object contains ini file options.") {
            DynamicPrintConfig cfg2;
            try {
                std::stringstream ss(serialized);
                cereal::BinaryInputArchive iarchive(ss);
                iarchive(cfg2);
            } catch (const std::runtime_error & /* e */) {
                // e.what();
            }
            REQUIRE(cfg == cfg2);
        }
    }
}
