#pragma once
// FORK(per-part-wall-generator): fork-owned header (cyberralf83/OrcaSlicer), not present upstream.
//
// Upstream's "Wall generator" (wall_generator) is an object level option, so every part of an object
// gets the same generator. wall_generator_override is a region level option, so it can be set on a
// part, a modifier or a layer range. Left on "inherit" it changes nothing.

#include <algorithm>

#include "libslic3r/Arachne/WallToolPaths.hpp"
#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/ExPolygon.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/libslic3r.h"

namespace Slic3r {

// The generator a region asks for, before spiral vase forces classic.
inline bool fork_wall_generator_is_arachne(const PrintObjectConfig &object_config, const PrintRegionConfig &region_config)
{
    switch (region_config.wall_generator_override.value) {
    case fwgoClassic: return false;
    case fwgoArachne: return true;
    default:          return object_config.wall_generator.value == PerimeterGeneratorType::Arachne;
    }
}

// The generator a region gets. As in upstream's dispatch, spiral_mode (the per layer flag that
// LayerRegion::make_perimeters() computes) forces classic.
inline bool fork_region_uses_arachne(const PrintObjectConfig &object_config, const PrintRegionConfig &region_config, bool spiral_mode)
{
    return fork_wall_generator_is_arachne(object_config, region_config) && !spiral_mode;
}

// Some region with slices on the layer asks for Arachne. Without such a region: the object's option.
inline bool fork_layer_uses_arachne(const Layer &layer)
{
    const PrintObjectConfig &object_config = layer.object()->config();
    bool                     any_region    = false;
    for (const LayerRegion *layerm : layer.regions())
        if (!layerm->slices.empty()) {
            if (fork_wall_generator_is_arachne(object_config, layerm->region().config()))
                return true;
            any_region = true;
        }
    return !any_region && object_config.wall_generator.value == PerimeterGeneratorType::Arachne;
}

// Some region with slices on the layer has an override, so the object's option does not tell
// which generator printed the layer.
inline bool fork_layer_has_wall_generator_override(const Layer &layer)
{
    for (const LayerRegion *layerm : layer.regions())
        if (!layerm->slices.empty() && layerm->region().config().wall_generator_override.value != fwgoInherit)
            return true;
    return false;
}

// PerimeterGenerator::printable_slices() for a layer with an override: the lower of the limits of the
// two generators (a third of the smallest nozzle, and Arachne's min_feature_size), which is what
// upstream does where spiral vase mixes them. It may keep a sliver that was never printed, but it
// never drops one that was.
inline ExPolygons fork_printable_slices_overridden(const ExPolygons        &slices,
                                                   int                      layer_id,
                                                   const PrintObjectConfig &object_config,
                                                   const PrintConfig       &print_config)
{
    const double classic_limit = *std::min_element(print_config.nozzle_diameter.values.begin(), print_config.nozzle_diameter.values.end()) / 3.;
    const double min_width = std::min(classic_limit, double(Arachne::make_paths_params(layer_id, object_config, print_config).min_feature_size));
    return min_width > EPSILON ? opening_ex(slices, float(scale_(min_width / 2.))) : slices;
}

} // namespace Slic3r
