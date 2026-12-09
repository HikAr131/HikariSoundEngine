# Upstream modifications

Hikari modifications dated 2026-10-04 are applied to a build copy of FxSound app at
`d8e7a23d37ed5939c2a3090a1c1756c7f2500b17`. The pinned submodule remains unchanged.
Every modified upstream file begins with a dated modification statement.

`patches/02-active-endpoint-enumeration.patch` adds the 2026-10-08 host boundary:
device enumeration and change monitoring both list only ACTIVE endpoints, matching
the host's playable endpoint list. An unplugged endpoint whose property store
fails cannot erase healthy active output classification. ACTIVE endpoint failures
still leave no classified output for the host to select. Existing endpoint state
callbacks and subsequent enumeration retain connection/disconnection detection.
GetAll failure exits report fixed step identifiers and available HRESULT values
to a temporary host startup diagnostic scope; no endpoint identity or free text
crosses this boundary. The default endpoint GetId HRESULT is assigned before its
existing failure check. Offline fixtures compile the real patched GetAll body and
replace COM creation and format lookup with synthetic endpoints, without opening
an audio device. This is source-level failure reproduction, not field-device proof.

`patches/01-headless-host.patch` changes only the following integration boundaries:

| Files | Modification and purpose |
| --- | --- |
| `dsp/DfxDspPrivate.cpp`, `audiopassthru/src/sndDevices/sndDevicesReg.cpp` | Product registry paths are rooted at `HKCU\SOFTWARE\Hikari1U\SoundEngine`, retaining the upstream version/vendor suffixes. DSP initialization errors become C++ errors handled by the host. The preset-list handle is initialized to NULL alongside the existing handle initialization. |
| Both `codedefs.h`, `operatingSystem.cpp` | Error diagnostics use the host logging hook instead of modal windows. |
| `sndDevicesInit.cpp` | Removes the unused `BladeMP3EncDLL.h` include. MP3 encoding is not compiled or distributed. |
| `AudioPassthruPrivate.cpp` | Replaces the DSP format/process calls with a host hook that serializes format, parameters and processing and prepends the compatible parametric EQ. The capture/playback loop and DSP mathematics are unchanged. |
| `sndDevicesSet.cpp` | Every upstream `SetDefaultEndpoint` call passes the host permission gate, including restoration. When allowed, `SND_DEVICES_DEFAULT` checks the live `eRender`/`eConsole` default endpoint and skips `SetDefaultEndpoint` (while retaining handle index updates) if it already matches the target endpoint; lookup failures fall back to the original write. `sndDevicesSetDfxDeviceSampleRateAndChannels` compares the current extensible device format against the target sample rate, channel count, block align, byte rate, and channel mask, and skips `SetDeviceFormat` when all five already match; non-extensible formats or zero/non-byte-aligned `wBitsPerSample` fall back to `SetDeviceFormat` without writing past `WAVEFORMATEX`, and `GetDeviceFormat` failure or NULL output releases `IPolicyConfigVista`. |
| `sndDevicesDeviceCallbacks.cpp` | Reports default-device changes to the host before the upstream early returns, allowing conflict accounting and yielding. |
| `sndDevicesImplementDeviceRules.cpp` | Uses the host's explicitly selected physical output after upstream selection. A missing requested endpoint fails closed, allowing fixed and debug output selection without an intermediate system default change. |
| `sndDevicesSetupDevices.cpp` | Validates float32 sample representation and supported channel layout before caching either endpoint format. Every capture/render `Initialize` call validates the actual fresh mix or closest-match format against the cached format; a mismatch becomes `AUDCLNT_E_UNSUPPORTED_FORMAT` before buffer initialization. The final playback `Initialize` HRESULT, success or failure, is reported to the host through `hikariOnPlaybackInitializeResult` immediately before the upstream failure branch; the upstream retry and park logic is unchanged. |
| Three registry implementation files under `audiopassthru/src/reg/` | Redirect registry calls through a host boundary; upstream writes outside the own HKCU root and all upstream deletes are rejected. Offline tests route all own-root reads/writes into a volatile temporary key under HKCU Software and remove it afterward. |

The build compiles only the source lists in the pinned `audiopassthru.vcxproj` and
`DfxDsp.vcxproj`, into static libraries, using x64 MSVC v143 and `/MT`.
GUI, JUCE, installer and auxiliary products are excluded.
Per the 2026-10-04 plan revision, the upstream graphic equalizer is always
disabled. Both graphic and parametric equalization run in the Hikari segment
before the upstream effects and always-active optimizer/limiter. No upstream
DSP mathematics or capture/playback-loop code is changed.
The upstream five-effect public setter takes a value in 0–10 and divides it by
10 before passing it to the SDK's 0–1 range and caching it. The public getter
returns that 0–1 cached value. Hikari passes protocol values directly, matching
the upstream controller's 0–10 setter path, and checks normalized readback.

Offline construction, processing and destruction exposed an uninitialized
`preset_list_handle_` in the pinned upstream constructor. All 96 stereo sine
blocks completed successfully before destruction raised access violation
`0xC0000005` at `prelstFreeUp+0x15`, called by `DfxDspPrivate::~DfxDspPrivate`.
The constructor now initializes that handle to NULL. The existing destructor,
audio loop and DSP mathematics remain unchanged.

The pinned `dsp/ptechDsp/Maximizer/Maxi32/Maxi32.c` sets `max_output` to
`0.966051` (line 91) and multiplies the input by it (lines 297 and 391), even
at zero dynamic boost. A low-level five-frequency sine comparison confirmed
a constant nominal attenuation of approximately 0.3 dB. The Hikari segment
calibrates the input to that unchanged optimizer by `1 / 0.966051`, after EQ
and before upstream processing, to meet the zero-effects flat-response target.
The calibration applies only to the processed path; the optimizer remains
active, and full-scale multichannel tests still require finite output at or
below unity.
The allowed 128-filter extreme (128 enabled PK filters at 1000 Hz, +20 dB,
Q 10, with +20 dB preamp) produced NaN inside upstream processing on the
second stereo block even at 0.001 input level. The host input calibration
therefore also replaces non-finite values with zero and bounds the signal
entering upstream to ±16 (24 dB above full scale). This boundary retains the
headroom exercised by the graphic maximum test while preventing the enormous
cascade values from overflowing upstream's single-precision calculations.
The upstream limiter still determines the final output; the extreme test
requires finite output no greater than unity at both low and full input levels
for 2, 4, 6 and 8 channels.

The format boundary accepts stereo float (legacy without a mask or extensible
mask `0x3`), true Quad (`0x33`), 5.1 back/side (`0x3f`/`0x60f`, whose six
positional samples retain the same upstream order), and standard 7.1 (`0x63f`).
All formats require 32-bit float, 32 valid bits where extensible, consistent
block alignment and byte rate, and a sample rate from 22050 through 192000 Hz.
Legacy multichannel formats, ambiguous/mismatched masks, and PCM are rejected.
The second mix-format query and both closest-match initialization paths must
retain every cached WAVEFORMATEX field, preventing a format change from leaving
the buffer-processing loop with a stale channel count or byte layout.

The pin includes the upstream 1.2.15 development line, including recent device
enumeration and shutdown work. Latency, drift, final-output disconnect and sleep
requests require a virtual machine or test hardware; offline DSP success does
not establish those results.

The signed `Version14/win10/x64` driver files are copied unchanged, except that
`fxvad.inf` gets back the CRLF line endings it had when it was signed: the upstream
repository stores it with LF, and the signed catalog only covers the CRLF bytes
(1.0.2). The build verifies the INF and the driver against the catalog. It does
not install drivers, alter default devices, play audio or create startup entries.

Offline measure isolation uses a fresh GUID in its volatile HKCU test key, in
addition to the PID. A reused PID cannot collide with a key left by an earlier
abnormal test exit. The process only deletes the exact key it created.

Host-side handling added in 1.0.1 (2026-10-04) changes no upstream code. The
host no longer toggles the upstream power switch for bypass: it renders bypass
as a 20 ms fade between the processed output and the untouched input, so the
upstream effects and optimizer keep running underneath and leaving bypass
fades back into a settled state. Upstream effect setters are called only when
a value changes, and the constant settings (power on, upstream EQ off, balance,
normalization, volume leveling, master gain) are applied once per DSP
instance; the setters stay serialized with processing because the upstream
DSP is not thread-safe. The playback `Initialize` report described in the
table above is the only new patch hook.

`patches/03-capture-gap.patch` (2026-11-24, 1.1.0) asks the loopback capture client for the device position of
every packet and reports it, with the packet flags, to the host right after `GetBuffer`. The capture loop itself
is unchanged. The host only uses the position to size a discontinuity that Windows reports.

`patches/04-worker-shutdown.patch` (2026-11-24, 1.1.0): the upstream destructor waits three seconds for its worker
and returns early when that times out, but the owner then freed the object the worker was still using. The owner
now keeps such an object allocated and reports it to the host; the worker has been told to stop and ends by itself.
All upstream objects share one static device state, so the host starts no new audio object before the worker has
ended, and starts again by itself then. It restores the default device on its own in between, as before.

1.1.2 (2026-12-07) adds host diagnostics for slow startup steps (including preflight),
total startup time, a timed-out request and the activity on the main thread, and a
persistent starting state. The protocol stays at version 2. The upstream sources,
patches, audio processing and driver files are unchanged from 1.1.1.

1.1.3 (2026-12-09) updates `sndDevicesSet.cpp` (generated into `patches/01-headless-host.patch`)
so reinitialization does not emit redundant endpoint-format resets and default-endpoint
notifications while capture streams (such as NVIDIA Instant Replay) are recording the
virtual endpoint:
- In `sndDevicesSetDeviceType` (`SND_DEVICES_DEFAULT`), after `hikariAllowDefaultSwitch`
  permits switching, the live `eRender`/`eConsole` default endpoint is queried via
  `IMMDeviceEnumerator`. When it already matches the target endpoint ID (case-insensitive),
  `IPolicyConfigVista::SetDefaultEndpoint` is skipped while keeping the handle's
  `priorDefaultDeviceNum` and `defaultDeviceNum` updates. Any enumeration/query failure
  or empty ID falls back to the original `SetDefaultEndpoint` call.
- In `sndDevicesSetDfxDeviceSampleRateAndChannels`, `GetDeviceFormat(..., FALSE, &pwfx)`
  is checked for `FAILED(hr) || pwfx == NULL` (releasing `IPolicyConfigVista` on error).
  When `pwfx` is a valid `WAVE_FORMAT_EXTENSIBLE` (`cbSize >= 22`, non-zero byte-aligned
  `wBitsPerSample`) whose sample rate, channel count, block align, average bytes per second,
  and channel mask already equal the computed target values, `SetDeviceFormat` is skipped.
  Any differing field, non-extensible format, or zero/non-byte-aligned `wBitsPerSample`
  falls back to `SetDeviceFormat` (writing `dwChannelMask` only when the extensible mask
  is present). Offline tests compile the real patched `sndDevicesSet.cpp` with COM fixtures
  covering same-value skips, isolated field-by-field writes, query failures, and zero COM
  reference leaks.

1.1.1 (2026-11-29) adds one host hook to `sndDevicesSetupDevices.cpp` (generated into `patches/01-headless-host.patch`):
each branch of the final playback setup reports the fresh mix format, the closest match and the cached format first
(`hikariOnPlaybackFormats`), and the 1U format check notes its verdict for that setup. When an `Output failure` is
logged, a separate `Output format` line follows: which branch ran (mix-first, closest-first, closest-retry), whether the
1U check (`host`) or Windows refused each format, and the three formats as fixed words and numbers, including every
field the cached-format comparison looks at. The cached copy is a plain `WAVEFORMATEX`, so only its base fields are
read. Nothing is accepted or refused differently, and the `Output failure` line itself is unchanged. One case stays
ambiguous: when Windows refuses the mix format with `AUDCLNT_E_UNSUPPORTED_FORMAT` and activating the client for the
closest-match retry then fails, upstream hands over only the final `E_FAIL`, and the line reads `mix-first mix windows`.

Host-side handling added in 1.1.1 changes no upstream code. Upstream hands the default back to the device it last
played to (`sndDevicesRestoreDefaultDevice`: user-selected, most recent playback, most recent, prior, original default);
its own call is still blocked by the host's default-switch gate, and the host hands back the recovery records instead,
which also carry each device's own volume. Those records were taken once per ownership, so a device picked in Windows
while the engine ran was not handed back: closing returned to the device from before the start. A real device picked
for the console or multimedia role now replaces both media records (with its own level, read before the host opens a
stream on it), and the saved state is written before the audio is restarted, for the guard. Both, because Windows moves console and
multimedia together and only the first of the two notifications passes the host's duplicate filter; restoring the
two roles to different devices leaves both on whichever is written last (measured in the test VM). In follow mode
this is upstream's most recent playback device. When the engine already plays to the picked device (a fixed output),
upstream has carried the card's level onto it, so the level saved before the engine first played to it is recorded
instead of the current one. A default can name a device that became active after the tick read its endpoint list;
the duplicate filter has already taken that notification, so the list is read once more before the choice is dropped
(this also lets follow mode move to a just-plugged device that Windows made the default).

Host-side handling added in 1.1.0 changes no upstream code. While the game profile is on, the upstream DSP is not
called at all. Measured with the five effects at zero it is not transparent: it delays by 36 frames and raises
sustained loud material by about 0.5 dB (residual about -25 dB for sine and square waves from 0.6 of full scale;
below that, and for noise and bursts, the output is bit-identical to a 36-frame delay). The profile ends in its own
limiter, so nothing depends on the upstream one. The host crossfades between the two paths over 20 ms after running
the entering one silently for 100 ms.
