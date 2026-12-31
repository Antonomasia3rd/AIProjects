#include "tile_text_layout_core.h"

namespace desktopstub::core
{

std::vector<tiletext::TileTextRegion> ComputeTileTextLayout(
    tiletext::TileSize size,
    const tiletext::TileTextInputs& inputs)
{
    return tiletext::ComputeTileTextLayout(size, inputs);
}

std::vector<tiletext::AdaptiveTileTextRegion> ComputeAdaptiveTileTextLayout(
    tiletext::TileSize size,
    const tiletext::TileTextInputs& inputs,
    double captionLineHeight,
    double titleLineHeight)
{
    return tiletext::ComputeAdaptiveTileTextLayout(size, inputs, captionLineHeight, titleLineHeight);
}

void TileSizeDimensions(tiletext::TileSize size, double& width, double& height)
{
    tiletext::TileSizeDimensions(size, width, height);
}

tiletext::TileFontSizes FontSizesForTile(tiletext::TileSize size)
{
    switch (size)
    {
    case tiletext::TileSize::Medium: return tiletext::MediumFontSizes();
    case tiletext::TileSize::Wide:   return tiletext::WideFontSizes();
    case tiletext::TileSize::Large:  return tiletext::LargeFontSizes();
    }
    return tiletext::TileFontSizes{};
}

} // namespace desktopstub::core
