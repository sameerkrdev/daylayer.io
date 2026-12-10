// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace daylayer::app {

class Palette;

// Shows and hides the palette `rounds` times, then measures idle memory and CPU with the
// palette hidden. Prints a report to stdout and quits the application with exit code 0.
void startBenchmark(Palette& palette, int rounds, double startupMs);

} // namespace daylayer::app
