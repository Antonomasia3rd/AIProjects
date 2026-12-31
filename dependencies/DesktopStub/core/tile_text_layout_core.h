#pragma once

// Stateless compiled entry points for DesktopStub's pure tile text layout
// engines (preset and adaptive). Leaves tile_text_layout.h,
// adaptive_tile_text_layout.h, and tile_text_layout_spec.inc intact so
// header-only unit tests and tools/TestTileTextLayout.ps1 remain unchanged.

#include <vector>

#include "../tile_text_layout.h"
#include "../adaptive_tile_text_layout.h"

namespace desktopstub::core
{

std::vector<tiletext::TileTextRegion> ComputeTileTextLayout(
    tiletext::TileSize size,
    const tiletext::TileTextInputs& inputs);

std::vector<tiletext::AdaptiveTileTextRegion> ComputeAdaptiveTileTextLayout(
    tiletext::TileSize size,
    const tiletext::TileTextInputs& inputs,
    double captionLineHeight,
    double titleLineHeight);

void TileSizeDimensions(tiletext::TileSize size, double& width, double& height);

tiletext::TileFontSizes FontSizesForTile(tiletext::TileSize size);

} // namespace desktopstub::core
