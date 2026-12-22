// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace daylayer::app {

// Sends Daylayer's own network calls the way the settings say (CMD-141); called again after a
// change. This computer itself, where Ollama listens, is always reached directly. Programs that
// Daylayer starts, such as Claude Code, go their own way.
void useProxySetting();

} // namespace daylayer::app
