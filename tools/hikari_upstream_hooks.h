// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#pragma once
#include <windows.h>
#include <mmsystem.h>
#include "hikari_upstream_logging.h"
class DfxDsp;
int hikariProcessAudio(DfxDsp*, float*, int, int, int, int, int, int);
bool hikariAllowDefaultSwitch(const wchar_t*);
void hikariOnDefaultDeviceChanged(int, int, const wchar_t*);
bool hikariGetPreferredOutput(wchar_t* buffer, int capacity);
bool hikariValidateAudioInitialization(const WAVEFORMATEX*, const WAVEFORMATEX*) noexcept;
void hikariOnPlaybackInitializeResult(HRESULT hr) noexcept;
void hikariOnPlaybackFormats(const WAVEFORMATEX* mix, const WAVEFORMATEX* closest, const WAVEFORMATEX* cached, int closestFirst) noexcept;
void hikariOnWorkerStuck(HANDLE thread) noexcept;
void hikariOnCapturePacket(int offset, int frames, unsigned long flags, unsigned long long position) noexcept;
void hikariBeginEnumeration() noexcept;
void hikariOnEnumerationFailure(int step, HRESULT result) noexcept;
LSTATUS WINAPI hikariRegCreateKeyExW(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD, REGSAM,
    const LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
LSTATUS WINAPI hikariRegOpenKeyExW(HKEY, LPCWSTR, DWORD, REGSAM, PHKEY);
LSTATUS WINAPI hikariRegDeleteKeyW(HKEY, LPCWSTR);
