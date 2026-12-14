#pragma once

#include <string>

// Orientation values match spice2x -autoorientation:
//   0 = portrait (DMDO_90), 1 = portrait flipped (DMDO_270),
//   2 = landscape (DMDO_DEFAULT), 3 = landscape flipped (DMDO_180).
// Applies a temporary (CDS_FULLSCREEN) change to the primary display.
// Returns false and fills `error` when the driver rejects it.
bool ApplyOrientation(int orientation, std::wstring* error);

// Restores the registry display mode if ApplyOrientation changed it.
void RestoreDisplay();

// Current primary display orientation in degrees (0/90/180/270), for diagnostics.
int CurrentOrientationDegrees();
