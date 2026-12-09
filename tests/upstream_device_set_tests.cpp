// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#include <windows.h>
#include <objbase.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include "hikari_upstream_hooks.h"
// PolicyConfig.h declares interface methods without pure specifiers; novtable suppresses an unimplemented base vtable.
#pragma push_macro("interface")
#undef interface
#define interface struct __declspec(novtable)
#include "PolicyConfig.h"
#pragma pop_macro("interface")
#include "codedefs.h"
#include "sndDevices.h"
#include "u_sndDevices.h"
#include <cstring>
#include <cwchar>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
constexpr const wchar_t* kVirtualId = L"{0.0.0.00000000}.{c3aedd8d-587f-46cd-93bd-c4599159e4e3}";
constexpr const wchar_t* kVirtualIdUpper = L"{0.0.0.00000000}.{C3AEDD8D-587F-46CD-93BD-C4599159E4E3}";
constexpr const wchar_t* kPhysicalId = L"{0.0.0.00000000}.{c4229a8b-bc37-4257-a082-037aadd22133}";

struct FixtureState {
    bool allowSwitch = true;
    int liveComObjects = 0;

    // Enumerator fixture controls
    HRESULT createEnumeratorHr = S_OK;
    bool createEnumeratorReturnsNull = false;
    HRESULT getDefaultHr = S_OK;
    bool getDefaultReturnsNull = false;
    HRESULT getIdHr = S_OK;
    bool getIdReturnsNull = false;
    std::wstring currentDefaultId = kVirtualId;
    unsigned enumeratorCreateCalls = 0;
    unsigned getDefaultCalls = 0;
    EDataFlow lastDefaultFlow = eCapture;
    ERole lastDefaultRole = eCommunications;

    // PolicyConfig fixture controls
    HRESULT createPolicyHr = S_OK;
    HRESULT setDefaultHr = S_OK;
    HRESULT getFormatHr = S_OK;
    bool getFormatReturnsNull = false;
    bool allocatePlainWaveFormatEx = false;
    HRESULT setFormatHr = S_OK;
    WAVEFORMATEXTENSIBLE currentFormat{};
    unsigned policyCreateCalls = 0;
    unsigned setDefaultCalls = 0;
    std::wstring lastSetDefaultId;
    ERole lastSetDefaultRole = eCommunications;
    unsigned getFormatCalls = 0;
    std::wstring lastGetFormatId;
    INT lastGetFormatDefaultFlag = -1;
    unsigned setFormatCalls = 0;
    std::wstring lastSetFormatId;
    WAVEFORMATEXTENSIBLE lastSetFormat{};
    bool plainFormatGuardIntact = true;
    static constexpr unsigned char kGuardByte = 0xA5;
};

FixtureState* gFixture = nullptr;

WAVEFORMATEXTENSIBLE makeExtensibleFormat(DWORD rate, WORD channels, WORD bits, WORD blockAlign, DWORD avgBytes, DWORD mask, WORD cbSize = 22) {
    WAVEFORMATEXTENSIBLE format{};
    format.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    format.Format.nChannels = channels;
    format.Format.nSamplesPerSec = rate;
    format.Format.nAvgBytesPerSec = avgBytes;
    format.Format.nBlockAlign = blockAlign;
    format.Format.wBitsPerSample = bits;
    format.Format.cbSize = cbSize;
    format.Samples.wValidBitsPerSample = bits;
    format.dwChannelMask = mask;
    format.SubFormat = {1, 0, 0x0010, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}};
    return format;
}

class FixtureDefaultDevice final : public IMMDevice {
public:
    FixtureDefaultDevice() { ++gFixture->liveComObjects; }
    ~FixtureDefaultDevice() { --gFixture->liveComObjects; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(IMMDevice)) return E_NOINTERFACE;
        *value = static_cast<IMMDevice*>(this); AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { auto left = --refs_; if (!left) delete this; return left; }
    HRESULT STDMETHODCALLTYPE Activate(REFIID, DWORD, PROPVARIANT*, void**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE OpenPropertyStore(DWORD, IPropertyStore**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetId(LPWSTR* value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (FAILED(gFixture->getIdHr)) return gFixture->getIdHr;
        if (gFixture->getIdReturnsNull) return S_OK;
        const auto length = gFixture->currentDefaultId.size() + 1;
        *value = static_cast<LPWSTR>(CoTaskMemAlloc(length * sizeof(wchar_t)));
        if (!*value) return E_OUTOFMEMORY;
        std::wmemcpy(*value, gFixture->currentDefaultId.c_str(), length);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetState(DWORD*) override { return E_NOTIMPL; }
private:
    ULONG refs_ = 1;
};

class FixtureDefaultEnumerator final : public IMMDeviceEnumerator {
public:
    FixtureDefaultEnumerator() { ++gFixture->liveComObjects; }
    ~FixtureDefaultEnumerator() { --gFixture->liveComObjects; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(IMMDeviceEnumerator)) return E_NOINTERFACE;
        *value = static_cast<IMMDeviceEnumerator*>(this); AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { auto left = --refs_; if (!left) delete this; return left; }
    HRESULT STDMETHODCALLTYPE EnumAudioEndpoints(EDataFlow, DWORD, IMMDeviceCollection**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetDefaultAudioEndpoint(EDataFlow flow, ERole role, IMMDevice** value) override {
        ++gFixture->getDefaultCalls;
        gFixture->lastDefaultFlow = flow;
        gFixture->lastDefaultRole = role;
        if (!value) return E_POINTER;
        *value = nullptr;
        if (FAILED(gFixture->getDefaultHr)) return gFixture->getDefaultHr;
        if (gFixture->getDefaultReturnsNull) return S_OK;
        *value = new FixtureDefaultDevice();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDevice(LPCWSTR, IMMDevice**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE RegisterEndpointNotificationCallback(IMMNotificationClient*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnregisterEndpointNotificationCallback(IMMNotificationClient*) override { return E_NOTIMPL; }
private:
    ULONG refs_ = 1;
};

class FixturePolicyConfigVista final : public IPolicyConfigVista {
public:
    FixturePolicyConfigVista() { ++gFixture->liveComObjects; }
    ~FixturePolicyConfigVista() { --gFixture->liveComObjects; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(IPolicyConfigVista)) return E_NOINTERFACE;
        *value = static_cast<IPolicyConfigVista*>(this); AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { auto left = --refs_; if (!left) delete this; return left; }
    HRESULT GetMixFormat(PCWSTR, WAVEFORMATEX**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR id, INT defaultFlag, WAVEFORMATEXTENSIBLE** out) override {
        ++gFixture->getFormatCalls;
        gFixture->lastGetFormatId = id ? id : L"";
        gFixture->lastGetFormatDefaultFlag = defaultFlag;
        if (!out) return E_POINTER;
        *out = nullptr;
        if (FAILED(gFixture->getFormatHr)) return gFixture->getFormatHr;
        if (gFixture->getFormatReturnsNull) return S_OK;
        if (gFixture->allocatePlainWaveFormatEx) {
            auto* raw = static_cast<unsigned char*>(CoTaskMemAlloc(sizeof(WAVEFORMATEXTENSIBLE)));
            if (!raw) return E_OUTOFMEMORY;
            std::memset(raw, FixtureState::kGuardByte, sizeof(WAVEFORMATEXTENSIBLE));
            std::memcpy(raw, &gFixture->currentFormat.Format, sizeof(WAVEFORMATEX));
            *out = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(raw);
            return S_OK;
        }
        auto* copy = static_cast<WAVEFORMATEXTENSIBLE*>(CoTaskMemAlloc(sizeof(WAVEFORMATEXTENSIBLE)));
        if (!copy) return E_OUTOFMEMORY;
        *copy = gFixture->currentFormat;
        *out = copy;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR id, WAVEFORMATEXTENSIBLE* format, WAVEFORMATEXTENSIBLE*) override {
        ++gFixture->setFormatCalls;
        gFixture->lastSetFormatId = id ? id : L"";
        if (format) {
            if (gFixture->allocatePlainWaveFormatEx) {
                const auto* tail = reinterpret_cast<const unsigned char*>(format) + sizeof(WAVEFORMATEX);
                for (std::size_t i = 0; i < sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX); ++i) {
                    if (tail[i] != FixtureState::kGuardByte) gFixture->plainFormatGuardIntact = false;
                }
                gFixture->lastSetFormat = {};
                gFixture->lastSetFormat.Format = format->Format;
            } else {
                gFixture->lastSetFormat = *format;
            }
        }
        return gFixture->setFormatHr;
    }
    HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, struct DeviceShareMode*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, struct DeviceShareMode*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR id, ERole role) override {
        ++gFixture->setDefaultCalls;
        gFixture->lastSetDefaultId = id ? id : L"";
        gFixture->lastSetDefaultRole = role;
        return gFixture->setDefaultHr;
    }
    HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) override { return E_NOTIMPL; }
private:
    ULONG refs_ = 1;
};

HRESULT WINAPI fixtureDeviceSetCoCreateInstance(REFCLSID type, LPUNKNOWN, DWORD, REFIID id, LPVOID* value) {
    if (!value) return E_POINTER;
    *value = nullptr;
    if (type == __uuidof(MMDeviceEnumerator) && id == __uuidof(IMMDeviceEnumerator)) {
        ++gFixture->enumeratorCreateCalls;
        if (FAILED(gFixture->createEnumeratorHr)) return gFixture->createEnumeratorHr;
        if (gFixture->createEnumeratorReturnsNull) return S_OK;
        *value = static_cast<IMMDeviceEnumerator*>(new FixtureDefaultEnumerator());
        return S_OK;
    }
    if (type == __uuidof(CPolicyConfigVistaClient) && id == __uuidof(IPolicyConfigVista)) {
        ++gFixture->policyCreateCalls;
        if (FAILED(gFixture->createPolicyHr)) return gFixture->createPolicyHr;
        *value = static_cast<IPolicyConfigVista*>(new FixturePolicyConfigVista());
        return S_OK;
    }
    return E_NOINTERFACE;
}

bool fixtureAllowDefaultSwitch(const wchar_t*) {
    return gFixture->allowSwitch;
}

std::unique_ptr<sndDevicesHdlType> makeHandle(int defaultIndex = 1) {
    auto handle = std::make_unique<sndDevicesHdlType>();
    handle->totalNumDevices = 2;
    handle->dfxDeviceNum = 0;
    handle->captureDeviceNum = 0;
    handle->playbackDeviceNum = 1;
    handle->defaultDeviceNum = defaultIndex;
    handle->priorDefaultDeviceNum = SND_DEVICES_DEVICE_NOT_PRESENT;
    wcscpy_s(handle->pwszID[0], PT_MAX_GENERIC_STRLEN, kVirtualId);
    wcscpy_s(handle->pwszID[1], PT_MAX_GENERIC_STRLEN, kPhysicalId);
    return handle;
}

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
} // namespace

// Compile the actual patched upstream sndDevicesSet.cpp with COM creation and the default gate replaced.
#define CoCreateInstance fixtureDeviceSetCoCreateInstance
#define hikariAllowDefaultSwitch fixtureAllowDefaultSwitch
#define sndDevicesSetDeviceType fixtureSndDevicesSetDeviceType
#define sndDevicesSetIconFileName fixtureSndDevicesSetIconFileName
#define sndDevicesSetDeviceName fixtureSndDevicesSetDeviceName
#define sndDevicesSetDefaultDeviceSelectionMode fixtureSndDevicesSetDefaultDeviceSelectionMode
#define sndDevicesSetDeviceEnabledStatus fixtureSndDevicesSetDeviceEnabledStatus
#define sndDevicesSetDeviceEnabledStatusFromGuid fixtureSndDevicesSetDeviceEnabledStatusFromGuid
#define sndDevicesSetDfxDeviceSampleRateAndChannels fixtureSndDevicesSetDfxDeviceSampleRateAndChannels
#define sndDevicesSetBufferSizeMilliSecs fixtureSndDevicesSetBufferSizeMilliSecs
#include "sndDevicesSet.cpp"
#undef sndDevicesSetBufferSizeMilliSecs
#undef sndDevicesSetDfxDeviceSampleRateAndChannels
#undef sndDevicesSetDeviceEnabledStatusFromGuid
#undef sndDevicesSetDeviceEnabledStatus
#undef sndDevicesSetDefaultDeviceSelectionMode
#undef sndDevicesSetDeviceName
#undef sndDevicesSetIconFileName
#undef sndDevicesSetDeviceType
#undef hikariAllowDefaultSwitch
#undef CoCreateInstance

namespace hikari {
void runUpstreamDeviceSetTests() {
    auto callSetDefault = [](FixtureState& fixture, int initialDefaultIndex) {
        gFixture = &fixture;
        auto handle = makeHandle(initialDefaultIndex);
        int resultFlag = SND_DEVICES_DEVICE_NOT_PRESENT;
        wchar_t target[PT_MAX_GENERIC_STRLEN]{};
        wcscpy_s(target, kVirtualId);
        const int ok = fixtureSndDevicesSetDeviceType(reinterpret_cast<PT_HANDLE*>(handle.get()), SND_DEVICES_DEFAULT, target, &resultFlag);
        require(ok == OKAY, "sndDevicesSetDeviceType failed unexpectedly");
        require(fixture.liveComObjects == 0, "Default endpoint check leaked COM objects");
        return std::pair<std::unique_ptr<sndDevicesHdlType>, int>(std::move(handle), resultFlag);
    };

    // 1. Same eRender/eConsole endpoint skips SetDefaultEndpoint and keeps handle state updates.
    {
        FixtureState fixture;
        fixture.currentDefaultId = kVirtualId;
        auto [handle, resultFlag] = callSetDefault(fixture, 1);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED, "Same default did not report completion");
        require(fixture.getDefaultCalls == 1 && fixture.lastDefaultFlow == eRender && fixture.lastDefaultRole == eConsole,
            "Default endpoint lookup did not query eRender/eConsole");
        require(fixture.setDefaultCalls == 0 && fixture.policyCreateCalls == 0,
            "Same default endpoint unexpectedly called SetDefaultEndpoint");
        require(handle->priorDefaultDeviceNum == 1 && handle->defaultDeviceNum == 0,
            "Skipped default switch lost handle index updates");
    }

    // 2. Case-insensitive match also skips SetDefaultEndpoint.
    {
        FixtureState fixture;
        fixture.currentDefaultId = kVirtualIdUpper;
        auto [handle, resultFlag] = callSetDefault(fixture, 0);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED, "Case-variant same default failed");
        require(fixture.setDefaultCalls == 0 && fixture.policyCreateCalls == 0,
            "Case-variant same default unexpectedly called SetDefaultEndpoint");
        require(handle->priorDefaultDeviceNum == 0 && handle->defaultDeviceNum == 0,
            "Case-variant skip lost handle index updates");
    }

    // 3. Different default endpoint (first enable from physical device) calls SetDefaultEndpoint.
    {
        FixtureState fixture;
        fixture.currentDefaultId = kPhysicalId;
        auto [handle, resultFlag] = callSetDefault(fixture, 1);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED, "Different default did not report completion");
        require(fixture.setDefaultCalls == 1 && fixture.lastSetDefaultId == kVirtualId && fixture.lastSetDefaultRole == eConsole,
            "Different default did not switch eConsole to the virtual endpoint");
        require(handle->priorDefaultDeviceNum == 1 && handle->defaultDeviceNum == 0,
            "Normal default switch did not update handle indexes");
    }

    // 4. Every default-lookup failure falls back to the original SetDefaultEndpoint path.
    for (int mode = 0; mode < 5; ++mode) {
        FixtureState fixture;
        if (mode == 0) fixture.createEnumeratorHr = E_FAIL;
        else if (mode == 1) fixture.createEnumeratorReturnsNull = true;
        else if (mode == 2) fixture.getDefaultHr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        else if (mode == 3) fixture.getDefaultReturnsNull = true;
        else if (mode == 4) fixture.getIdHr = E_FAIL;
        auto [handle, resultFlag] = callSetDefault(fixture, 1);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED, "Fallback default switch failed");
        require(fixture.setDefaultCalls == 1 && fixture.lastSetDefaultId == kVirtualId && fixture.lastSetDefaultRole == eConsole,
            "Unreadable default endpoint skipped SetDefaultEndpoint instead of falling back");
        require(handle->defaultDeviceNum == 0, "Fallback default switch did not update defaultDeviceNum");
    }
    {
        FixtureState fixture;
        fixture.getIdReturnsNull = true;
        auto [handle, resultFlag] = callSetDefault(fixture, 1);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setDefaultCalls == 1,
            "NULL GetId skipped SetDefaultEndpoint instead of falling back");
    }

    // 5. Host gate denial stops before querying defaults or calling PolicyConfig.
    {
        FixtureState fixture;
        fixture.allowSwitch = false;
        fixture.currentDefaultId = kPhysicalId;
        auto [handle, resultFlag] = callSetDefault(fixture, 1);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED, "Blocked default switch changed resultFlag");
        require(fixture.enumeratorCreateCalls == 0 && fixture.policyCreateCalls == 0 && fixture.setDefaultCalls == 0,
            "Blocked default switch touched COM interfaces");
        require(handle->defaultDeviceNum == 1, "Blocked default switch mutated defaultDeviceNum");
    }

    auto callSetFormat = [](FixtureState& fixture, int rateFlag, int channels) {
        gFixture = &fixture;
        auto handle = makeHandle(0);
        int resultFlag = SND_DEVICES_DEVICE_NOT_PRESENT;
        const int ok = fixtureSndDevicesSetDfxDeviceSampleRateAndChannels(
            reinterpret_cast<PT_HANDLE*>(handle.get()), rateFlag, channels, &resultFlag);
        require(ok == OKAY, "sndDevicesSetDfxDeviceSampleRateAndChannels failed unexpectedly");
        require(fixture.liveComObjects == 0, "Device format update leaked COM objects");
        return resultFlag;
    };

    // 6. Identical extensible formats skip SetDeviceFormat across 48/44.1 kHz and 2/6/8 channels.
    struct FormatCase { int rateFlag; DWORD rate; WORD channels; WORD bits; DWORD mask; };
    const FormatCase matchingCases[] = {
        {SND_DEVICES_DFX_SAMP_FREQ_48, 48000, 2, 24, 3},
        {SND_DEVICES_DFX_SAMP_FREQ_44_1, 44100, 2, 24, 3},
        {SND_DEVICES_DFX_SAMP_FREQ_48, 48000, 6, 24, 1551},
        {SND_DEVICES_DFX_SAMP_FREQ_48, 48000, 8, 16, 1599},
    };
    for (const auto& tc : matchingCases) {
        FixtureState fixture;
        const WORD align = static_cast<WORD>(tc.channels * tc.bits / 8);
        fixture.currentFormat = makeExtensibleFormat(tc.rate, tc.channels, tc.bits, align, tc.rate * align, tc.mask);
        const int resultFlag = callSetFormat(fixture, tc.rateFlag, tc.channels);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED, "Matching format did not report completion");
        require(fixture.getFormatCalls == 1 && fixture.lastGetFormatId == kVirtualId && fixture.lastGetFormatDefaultFlag == FALSE,
            "Format check did not query current device format");
        require(fixture.setFormatCalls == 0, "Matching device format unexpectedly called SetDeviceFormat");
    }

    // 7. Differing in any single target field calls SetDeviceFormat with corrected fields.
    // 7a. Sample rate differs (44100 -> 48000, realistic + sample-rate-only isolation)
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(44100, 2, 24, 6, 44100 * 6, 3);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1,
            "Sample rate change did not call SetDeviceFormat");
        require(fixture.lastSetFormat.Format.nSamplesPerSec == 48000 && fixture.lastSetFormat.Format.nAvgBytesPerSec == 288000,
            "Sample rate change wrote unexpected format fields");
    }
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(44100, 2, 24, 6, 288000, 3);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1 &&
            fixture.lastSetFormat.Format.nSamplesPerSec == 48000,
            "Isolated sample rate mismatch did not call SetDeviceFormat");
    }
    // 7b. Channel count differs (2 -> 6, realistic + channel-count-only isolation)
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(48000, 2, 24, 6, 288000, 3);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 6);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1,
            "Channel count change did not call SetDeviceFormat");
        require(fixture.lastSetFormat.Format.nChannels == 6 && fixture.lastSetFormat.Format.nBlockAlign == 18 &&
            fixture.lastSetFormat.Format.nAvgBytesPerSec == 864000 && fixture.lastSetFormat.dwChannelMask == 1551,
            "Channel count change wrote unexpected format fields");
    }
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(48000, 4, 24, 18, 864000, 1551);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 6);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1 &&
            fixture.lastSetFormat.Format.nChannels == 6,
            "Isolated channel count mismatch did not call SetDeviceFormat");
    }
    // 7c. Block align differs alone
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(48000, 2, 24, 4, 288000, 3);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1 &&
            fixture.lastSetFormat.Format.nBlockAlign == 6,
            "Block align mismatch did not call SetDeviceFormat");
    }
    // 7d. Average bytes per second differs alone
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(48000, 2, 24, 6, 192000, 3);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1 &&
            fixture.lastSetFormat.Format.nAvgBytesPerSec == 288000,
            "Byte rate mismatch did not call SetDeviceFormat");
    }
    // 7e. Channel mask differs alone
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(48000, 6, 24, 18, 864000, 63);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 6);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1 &&
            fixture.lastSetFormat.dwChannelMask == 1551,
            "Channel mask mismatch did not call SetDeviceFormat");
    }

    // 8. Unreadable, non-extensible, or malformed formats fall back safely without skipping or OOB writes.
    // 8a. Plain WAVEFORMATEX (non-extensible, cbSize == 0): must not skip and must not write past WAVEFORMATEX.
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(48000, 2, 24, 6, 288000, 3, 0);
        fixture.currentFormat.Format.wFormatTag = WAVE_FORMAT_PCM;
        fixture.allocatePlainWaveFormatEx = true;
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1,
            "Non-extensible format skipped SetDeviceFormat");
        require(fixture.plainFormatGuardIntact, "Non-extensible format wrote past WAVEFORMATEX into dwChannelMask");
    }
    // 8b. Extensible tag with truncated cbSize < 22: must not skip and must not write past WAVEFORMATEX.
    {
        FixtureState fixture;
        fixture.currentFormat = makeExtensibleFormat(48000, 2, 24, 6, 288000, 3, 12);
        fixture.allocatePlainWaveFormatEx = true;
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1 &&
            fixture.plainFormatGuardIntact,
            "Short cbSize extensible format skipped SetDeviceFormat or wrote out of bounds");
    }
    // 8c. Zero or non-byte-aligned wBitsPerSample: must not skip.
    for (WORD badBits : {WORD(0), WORD(12)}) {
        FixtureState fixture;
        const WORD align = static_cast<WORD>(2 * badBits / 8);
        fixture.currentFormat = makeExtensibleFormat(48000, 2, badBits, align, 48000 * align, 3);
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_OPERATION_COMPLETED && fixture.setFormatCalls == 1,
            "Malformed bit depth skipped SetDeviceFormat");
    }
    // 8d. GetDeviceFormat failure or NULL pointer fails cleanly and releases IPolicyConfigVista.
    {
        FixtureState fixture;
        fixture.getFormatHr = E_FAIL;
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_GET_FORMAT_FAILED && fixture.setFormatCalls == 0,
            "GetDeviceFormat failure did not abort cleanly");
    }
    {
        FixtureState fixture;
        fixture.getFormatReturnsNull = true;
        const int resultFlag = callSetFormat(fixture, SND_DEVICES_DFX_SAMP_FREQ_48, 2);
        require(resultFlag == SND_DEVICES_DEVICE_GET_FORMAT_FAILED && fixture.setFormatCalls == 0,
            "NULL GetDeviceFormat output did not abort cleanly");
    }
}
} // namespace hikari
