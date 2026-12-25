// Exporting the tilesets as PNG images.
#pragma once
#include <string>
#include <vector>
#include "tileset.h"

// Write every tileset (not the tilemaps or animation viewers) to `folder` (UTF-8, must exist) as
// "<name>.png", one image pixel per tileset pixel, with its transparency and without its overlay
// color. Characters a file name cannot have become '_', and tilesets sharing a name get " 2",
// " 3"... in the order they were created. Existing files are replaced, each only once its new
// version is fully written. False (and logged) if any could not be written.
bool exportTilesets(const std::string& folder, const std::vector<Tileset>& sets);

// How many files already in `folder` that export would replace.
int countExisting(const std::string& folder, const std::vector<Tileset>& sets);
