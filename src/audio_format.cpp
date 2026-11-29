// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#include "audio_format.h"
#include "output_recovery.h"
#include <cstdio>

namespace hikari {
bool validateAudioFormat(const WAVEFORMATEX* format) noexcept {
    if (!format || format->wBitsPerSample != 32 || format->nSamplesPerSec < 22050 ||
        format->nSamplesPerSec > 192000 || format->nBlockAlign != format->nChannels * sizeof(float) ||
        format->nAvgBytesPerSec != format->nSamplesPerSec * format->nBlockAlign) return false;
    if (format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT)
        return format->nChannels == 2 && format->cbSize == 0;
    if (format->wFormatTag != WAVE_FORMAT_EXTENSIBLE ||
        format->cbSize < sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) return false;
    const auto* extended = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format);
    constexpr GUID floatSubFormat = {3, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
    if (extended->Samples.wValidBitsPerSample != 32 ||
        !IsEqualGUID(extended->SubFormat, floatSubFormat)) return false;
    const DWORD mask = extended->dwChannelMask;
    switch (format->nChannels) {
    case 2: return mask == 0x3;
    case 4: return mask == 0x33;
    case 6: return mask == 0x3f || mask == 0x60f;
    case 8: return mask == 0x63f;
    default: return false;
    }
}
bool matchesCachedAudioFormat(const WAVEFORMATEX* format, const WAVEFORMATEX& cached) noexcept {
    return validateAudioFormat(format) && format->wFormatTag == cached.wFormatTag &&
        format->nChannels == cached.nChannels && format->nSamplesPerSec == cached.nSamplesPerSec &&
        format->nAvgBytesPerSec == cached.nAvgBytesPerSec && format->nBlockAlign == cached.nBlockAlign &&
        format->wBitsPerSample == cached.wBitsPerSample && format->cbSize == cached.cbSize;
}
std::string describeAudioFormat(const WAVEFORMATEX* format, bool withExtension) {
    if (!format) return "none";
    const char* kind = "other";
    unsigned valid = 0;
    unsigned long mask = 0;
    if (format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) kind = "float";
    else if (format->wFormatTag == WAVE_FORMAT_PCM) kind = "pcm";
    else if (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        if (!withExtension) kind = "ext";
        else if (format->cbSize < sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) kind = "ext-short";
        else {
            const auto* extended = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format);
            constexpr GUID floatSubFormat = {3, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
            constexpr GUID pcmSubFormat = {1, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
            kind = IsEqualGUID(extended->SubFormat, floatSubFormat) ? "ext-float" : IsEqualGUID(extended->SubFormat, pcmSubFormat) ? "ext-pcm" : "ext-other";
            valid = extended->Samples.wValidBitsPerSample;
            mask = extended->dwChannelMask;
        }
    }
    // Every field the cached-format comparison looks at is here, so two lines that read the same compared the same.
    char text[128] = {};
    std::snprintf(text, sizeof(text), "%s/%u/%lu/%u/%u/0x%08lX/%u/%lu/%u", kind, static_cast<unsigned>(format->nChannels),
        static_cast<unsigned long>(format->nSamplesPerSec), static_cast<unsigned>(format->wBitsPerSample), valid, mask,
        static_cast<unsigned>(format->nBlockAlign), static_cast<unsigned long>(format->nAvgBytesPerSec), static_cast<unsigned>(format->cbSize));
    return text;
}
}
bool hikariValidateAudioInitialization(const WAVEFORMATEX* format, const WAVEFORMATEX* cached) noexcept {
    const bool accepted = cached && hikari::matchesCachedAudioFormat(format, *cached);
    hikari::notePlaybackFormatCheck(cached, accepted);
    return accepted;
}
