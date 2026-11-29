// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <string>

namespace hikari {
bool validateAudioFormat(const WAVEFORMATEX* format) noexcept;
bool matchesCachedAudioFormat(const WAVEFORMATEX* format, const WAVEFORMATEX& cached) noexcept;
// Fixed-vocabulary form for the engine log: kind/channels/rate/bits/valid bits/channel mask/block align/bytes per
// second/cbSize, or "none".
// Without the extension (a plain WAVEFORMATEX copy, as upstream caches it) an extensible format reads "ext", 0, 0.
std::string describeAudioFormat(const WAVEFORMATEX* format, bool withExtension = true);
void runAudioFormatTests();
}

bool hikariValidateAudioInitialization(const WAVEFORMATEX* format, const WAVEFORMATEX* cached) noexcept;
