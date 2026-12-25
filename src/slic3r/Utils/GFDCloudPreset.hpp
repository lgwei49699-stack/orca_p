#ifndef slic3r_GFDCloudPreset_hpp_
#define slic3r_GFDCloudPreset_hpp_

#include "libslic3r/PresetBundle.hpp"

#include <memory>
#include <string>

namespace Slic3r::GFD {

struct CloudConfigBaseline
{
    Preset printer{Preset::TYPE_PRINTER, {}};
    Preset filament{Preset::TYPE_FILAMENT, {}};
    Preset process{Preset::TYPE_PRINT, {}};
};

// Import restores the previous selection before recording the new process.
// A successful cloud upload, in contrast, records the edited configuration.
inline std::shared_ptr<const CloudConfigBaseline> cloud_config_baseline(PresetBundle& bundle, const std::string& imported_process)
{
    const Preset* process = imported_process.empty() ? &bundle.prints.get_edited_preset() :
                                                       bundle.prints.find_preset(imported_process, false, true);
    if (process == nullptr)
        return {};

    auto baseline             = std::make_shared<CloudConfigBaseline>();
    baseline->printer.config  = bundle.printers.get_edited_preset().config;
    baseline->filament.config = bundle.filaments.get_edited_preset().config;
    baseline->process.config  = process->config;
    return baseline;
}

// Embedded process presets may contain only differences from a system parent.
// The project snapshot records the effective values, including inherited values
// and unsaved edits. Never replace those with local defaults or parent profiles.
inline DynamicPrintConfig cloud_process_config(const DynamicPrintConfig& project_config, const DynamicPrintConfig* embedded_config)
{
    DynamicPrintConfig result;
    for (const std::string& key : Preset::print_options()) {
        const ConfigOption* option = project_config.option(key);
        if (option == nullptr && embedded_config != nullptr)
            option = embedded_config->option(key);
        if (option != nullptr)
            result.set_key_value(key, option->clone());
    }
    return result;
}

} // namespace Slic3r::GFD

#endif
