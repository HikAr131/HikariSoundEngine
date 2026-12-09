// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
import fs from 'node:fs';
import path from 'node:path';
const root=path.resolve(import.meta.dirname,'..');
const stripComments = value => value.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, '');
const functionBody = (source, name) => {
  const definitions = [...source.matchAll(new RegExp(`\\bint\\s+PT_DECLSPEC\\s+${name}\\s*\\(`, 'g'))];
  if (definitions.length !== 1) throw new Error(`Expected one definition of ${name}`);
  const open = source.indexOf('{', definitions[0].index);
  for (let index = open, depth = 0; open >= 0 && index < source.length; ++index) {
    const char = source[index];
    if (char === '"' || char === "'") {
      for (++index; index < source.length && source[index] !== char; ++index) if (source[index] === '\\') ++index;
    } else if (char === '{') ++depth;
    else if (char === '}' && --depth === 0) return {start: open, end: index + 1};
  }
  throw new Error(`Unterminated definition of ${name}`);
};
const patch=fs.readFileSync(path.join(root,'patches/01-headless-host.patch'),'utf8');
for(const match of patch.matchAll(/^\+\+\+ b\/(.+)$/gm)) {
  const file=path.join(root,'build/upstream',match[1]);
  if(!fs.readFileSync(file,'utf8').startsWith('// Hikari modification 2026-10-04:')) throw new Error(`Patch was not applied: ${file}`);
}
const activePatch = fs.readFileSync(path.join(root, 'patches/02-active-endpoint-enumeration.patch'), 'utf8');
for (const match of activePatch.matchAll(/^\+\+\+ b\/(.+)$/gm)) {
  const file = path.join(root, 'build/upstream', match[1]);
  if (!fs.readFileSync(file, 'utf8').startsWith('// Hikari modification 2026-10-08:')) throw new Error(`Active endpoint patch was not applied: ${file}`);
}
for (const name of ['03-capture-gap.patch', '04-worker-shutdown.patch']) {
  const text = fs.readFileSync(path.join(root, 'patches', name), 'utf8');
  for (const match of text.matchAll(/^\+\+\+ b\/(.+)$/gm)) {
    const file = path.join(root, 'build/upstream', match[1]);
    if (!fs.readFileSync(file, 'utf8').startsWith('// Hikari modification 2026-11-24:')) throw new Error(`Patch ${name} was not applied: ${file}`);
  }
}
const audio=fs.readFileSync(path.join(root,'build/upstream/audiopassthru/src/AudioPassthru/AudioPassthruPrivate.cpp'),'utf8');
if(!audio.includes('hikariProcessAudio(p_dfx_dsp_') || /p_dfx_dsp_->(?:setSignalFormat|processAudio)\(/.test(audio)) throw new Error('DSP calls must be serialized by host');
const device = stripComments(fs.readFileSync(path.join(root, 'build/upstream/audiopassthru/src/sndDevices/sndDevicesSet.cpp'), 'utf8'));
if (!device.includes('if (!hikariAllowDefaultSwitch(cast_handle->pwszID[device_index_num])) return OKAY;'))
  throw new Error('Default-device host gate absent');
const setDeviceType = functionBody(device, 'sndDevicesSetDeviceType');
const setDeviceTypeBody = device.slice(setDeviceType.start, setDeviceType.end);
const setDefaultAt = setDeviceTypeBody.indexOf('pPolicyConfig->SetDefaultEndpoint(cast_handle->pwszID[device_index_num], reserved);');
const defaultSkipMatch = setDeviceTypeBody.match(
  /if\s*\(\s*!hikariAllowDefaultSwitch\(cast_handle->pwszID\[device_index_num\]\)\s*\)\s*return\s+OKAY;\s*\{\s*bool\s+hikariAlreadyDefault\s*=\s*false;[\s\S]*?GetDefaultAudioEndpoint\(\s*eRender\s*,\s*reserved\s*,\s*&pDefaultDevice\s*\)[\s\S]*?GetId\(\s*&pwszCurrentDefault\s*\)[\s\S]*?hikariAlreadyDefault\s*=\s*\(\s*_wcsicmp\(\s*pwszCurrentDefault\s*,\s*cast_handle->pwszID\[device_index_num\]\s*\)\s*==\s*0\s*\)\s*;\s*CoTaskMemFree\(\s*pwszCurrentDefault\s*\)\s*;\s*\}\s*pDefaultDevice->Release\(\)\s*;\s*\}\s*pEnumerator->Release\(\)\s*;\s*\}\s*if\s*\(\s*hikariAlreadyDefault\s*\)\s*\{\s*cast_handle->priorDefaultDeviceNum\s*=\s*cast_handle->defaultDeviceNum\s*;\s*cast_handle->defaultDeviceNum\s*=\s*device_index_num\s*;\s*return\s+OKAY\s*;\s*\}\s*\}/);
if (setDefaultAt < 0 || !defaultSkipMatch || defaultSkipMatch.index + defaultSkipMatch[0].length > setDefaultAt)
  throw new Error('Same-endpoint eRender/eConsole default skip absent or misplaced in sndDevicesSetDeviceType');
const setFormatFn = functionBody(device, 'sndDevicesSetDfxDeviceSampleRateAndChannels');
const setFormatBody = device.slice(setFormatFn.start, setFormatFn.end);
const setFormatAt = setFormatBody.indexOf('pPolicyConfigVista->SetDeviceFormat(cast_handle->pwszID[cast_handle->dfxDeviceNum], pwfx, NULL);');
const getFormatGuard = setFormatBody.match(
  /pwfx\s*=\s*NULL\s*;\s*hr\s*=\s*pPolicyConfigVista->GetDeviceFormat\(\s*cast_handle->pwszID\[cast_handle->dfxDeviceNum\]\s*,\s*FALSE\s*,\s*&pwfx\s*\)\s*;\s*if\s*\(\s*FAILED\(\s*hr\s*\)\s*\|\|\s*pwfx\s*==\s*NULL\s*\)\s*\{\s*\*ip_resultFlag\s*=\s*SND_DEVICES_DEVICE_GET_FORMAT_FAILED\s*;\s*pPolicyConfigVista->Release\(\)\s*;\s*SND_DEVICES_SET_STATUS_AND_RETURN_OK\(\s*SND_DEVICES_DEVICE_GET_FORMAT_FAILED\s*\)\s*;\s*\}/);
const formatSkipMatch = setFormatBody.match(
  /const\s+bool\s+hikariHasExtensibleMask\s*=\s*pwfx->Format\.wFormatTag\s*==\s*WAVE_FORMAT_EXTENSIBLE\s*&&\s*pwfx->Format\.cbSize\s*>=\s*\(\s*sizeof\(\s*WAVEFORMATEXTENSIBLE\s*\)\s*-\s*sizeof\(\s*WAVEFORMATEX\s*\)\s*\)\s*;\s*if\s*\(\s*hikariHasExtensibleMask\s*&&\s*pwfx->Format\.wBitsPerSample\s*>\s*0\s*&&\s*\(\s*pwfx->Format\.wBitsPerSample\s*%\s*8\s*\)\s*==\s*0\s*&&\s*pwfx->Format\.nSamplesPerSec\s*==\s*hikariTargetSamplesPerSec\s*&&\s*pwfx->Format\.nChannels\s*==\s*hikariTargetChannels\s*&&\s*pwfx->Format\.nBlockAlign\s*==\s*hikariTargetBlockAlign\s*&&\s*pwfx->Format\.nAvgBytesPerSec\s*==\s*hikariTargetAvgBytesPerSec\s*&&\s*pwfx->dwChannelMask\s*==\s*hikariTargetChannelMask\s*\)\s*\{\s*CoTaskMemFree\(\s*pwfx\s*\)\s*;\s*pPolicyConfigVista->Release\(\)\s*;\s*return\(\s*OKAY\s*\)\s*;\s*\}/);
const assignBlockMatch = setFormatBody.match(
  /pwfx->Format\.nSamplesPerSec\s*=\s*hikariTargetSamplesPerSec\s*;\s*pwfx->Format\.nChannels\s*=\s*hikariTargetChannels\s*;\s*pwfx->Format\.nBlockAlign\s*=\s*hikariTargetBlockAlign\s*;\s*pwfx->Format\.nAvgBytesPerSec\s*=\s*hikariTargetAvgBytesPerSec\s*;\s*if\s*\(\s*hikariHasExtensibleMask\s*\)\s*pwfx->dwChannelMask\s*=\s*hikariTargetChannelMask\s*;/);
if (setFormatAt < 0 || !getFormatGuard || !formatSkipMatch || !assignBlockMatch ||
    getFormatGuard.index + getFormatGuard[0].length > formatSkipMatch.index ||
    formatSkipMatch.index + formatSkipMatch[0].length > assignBlockMatch.index ||
    !/^\s*$/.test(setFormatBody.slice(formatSkipMatch.index + formatSkipMatch[0].length, assignBlockMatch.index)) ||
    assignBlockMatch.index + assignBlockMatch[0].length > setFormatAt ||
    !/^\s*hr\s*=\s*$/.test(setFormatBody.slice(assignBlockMatch.index + assignBlockMatch[0].length, setFormatAt)))
  throw new Error('Same-format skip or format assignment block absent or misplaced in sndDevicesSetDfxDeviceSampleRateAndChannels');
const enumeration = stripComments(fs.readFileSync(path.join(root, 'build/upstream/audiopassthru/src/sndDevices/sndDevices_GetAll.cpp'), 'utf8'));
const monitoring = stripComments(fs.readFileSync(path.join(root, 'build/upstream/audiopassthru/src/sndDevices/sndDevicesReInit.cpp'), 'utf8'));
for (const source of [enumeration, monitoring]) {
  if ([...source.matchAll(/EnumAudioEndpoints\(eRender,\s*DEVICE_STATE_ACTIVE,\s*&pCollectionAllDevices\)/g)].length !== 1 || /\bDEVICE_STATE_UNPLUGGED\b/.test(source))
    throw new Error('Active endpoint enumeration and change monitoring must use the same active-only list');
}
if (!enumeration.includes('hr = pDefaultDevice->GetId(&pwszIDdefault);') || !enumeration.includes('hikariBeginEnumeration();'))
  throw new Error('Default endpoint HRESULT or enumeration diagnostic reset absent');
for (let step = 1; step <= 10; ++step) {
  const code = step === 8 || step === 10 ? '0' : 'hr';
  if ([...enumeration.matchAll(new RegExp(`hikariOnEnumerationFailure\\(${step}, ${code}\\);`, 'g'))].length !== (step === 5 ? 2 : 1))
    throw new Error(`Enumeration failure diagnostic ${step} absent or duplicated`);
}
const passthru = stripComments(fs.readFileSync(path.join(root, 'build/upstream/audiopassthru/src/AudioPassthru/AudioPassthru.cpp'), 'utf8'));
const passthruHeader = stripComments(fs.readFileSync(path.join(root, 'build/upstream/audiopassthru/include/u_AudioPassthru.h'), 'utf8'));
if (!/AudioPassthru::~AudioPassthru\(\)\s*\{\s*if \(data_ != NULL && !data_->hikariWorkerStopped\(\)\) return;\s*delete data_;\s*\}/.test(passthru) ||
    [...passthru.matchAll(/delete data_;/g)].length !== 1 ||
    !/bool hikariWorkerStopped\(\)\s*\{\s*int timedOut = IS_FALSE;\s*if \(killProcessingThread\(&timedOut\) == OKAY && !timedOut\) return true;\s*hikariOnWorkerStuck\(hProcessingThread_\);\s*return false;\s*\}/.test(passthruHeader))
  throw new Error('An audio object whose worker still runs must not be freed');
const capture = stripComments(fs.readFileSync(path.join(root, 'build/upstream/audiopassthru/src/sndDevices/sndDevicesDoCapture.cpp'), 'utf8'));
if ([...capture.matchAll(/pAudioCaptureLoopback->GetBuffer\(&\(cast_handle->pDataPacketCapture\), &\(cast_handle->numCaptureFramesAvailable\), &flags,\s*&hikariDevicePosition, NULL\);\s*if \(FAILED\(hr\)\) goto Exit;\s*hikariOnCapturePacket\(static_cast<int>\(cast_handle->capturedFramesCount\), static_cast<int>\(cast_handle->numCaptureFramesAvailable\), flags, hikariDevicePosition\);/g)].length !== 1 ||
    [...capture.matchAll(/->GetBuffer\(/g)].length !== 1)
  throw new Error('Every captured packet must be reported with its flags and position, right after it was read');
const setup = stripComments(fs.readFileSync(path.join(root, 'build/upstream/audiopassthru/src/sndDevices/sndDevicesSetupDevices.cpp'), 'utf8'));
const initializations = [...setup.matchAll(/cast_handle->pAudioClient(Capture|Playback)->Initialize\(/g)];
const guardPattern = /hr\s*=\s*hikariValidateAudioInitialization\((pwfx|pClosestMatch),\s*&cast_handle->wfx(Capture|Playback)\)\s*\?\s*cast_handle->pAudioClient(Capture|Playback)->Initialize\(([\s\S]*?)\)\s*:\s*AUDCLNT_E_UNSUPPORTED_FORMAT\s*;/g;
const guarded = [...setup.matchAll(guardPattern)];
if (initializations.length !== 4 || guarded.length !== initializations.length ||
    guarded.filter(match => match[2] === 'Capture').length !== 1 ||
    guarded.filter(match => match[1] === 'pClosestMatch').length !== 2 ||
    guarded.some(match => match[2] !== match[3] ||
      !new RegExp(`,\\s*${match[1]},\\s*NULL\\s*$`).test(match[4])))
  throw new Error('Every WASAPI Initialize call must validate its actual format against the corresponding cached format');
const requireHook = (condition, message) => { if (!condition) throw new Error(`Playback Initialize result hook ${message}`); };
const playback = functionBody(setup, 'sndDevicesFinalSetupPlaybackDevice');
const hookMentions = [...setup.matchAll(/\bhikariOnPlaybackInitializeResult\b/g)];
const hookCalls = [...setup.matchAll(/\bhikariOnPlaybackInitializeResult\(hr\);/g)];
requireHook(hookMentions.length === 1 && hookCalls.length === 1, 'must appear exactly once, as hikariOnPlaybackInitializeResult(hr);');
const hookStart = hookCalls[0].index, hookEnd = hookStart + hookCalls[0][0].length;
requireHook(hookStart > playback.start && hookEnd < playback.end, 'must be inside sndDevicesFinalSetupPlaybackDevice');
const playbackGuards = [...setup.slice(playback.start, playback.end).matchAll(guardPattern)];
requireHook(playbackGuards.length === 3 && playbackGuards.every(match => match[2] === 'Playback') &&
  playback.start + playbackGuards[2].index + playbackGuards[2][0].length <= hookStart,
  'must follow the last guarded Playback Initialize');
// Each playback branch reports its formats before its first Initialize, so the failure log can name the branch.
const playbackBody = setup.slice(playback.start, playback.end);
const formatReports = [...setup.matchAll(/\bhikariOnPlaybackFormats\b/g)];
const formatCalls = [...playbackBody.matchAll(/\bhikariOnPlaybackFormats\(pwfx, pClosestMatch, &cast_handle->wfxPlayback, ([01])\);/g)];
const supportedAt = playbackBody.indexOf('->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED, pwfx, &pClosestMatch) == S_FALSE && pClosestMatch != NULL)');
const mixFreedAt = playbackBody.indexOf('CoTaskMemFree(pwfx);', supportedAt);
if (formatReports.length !== 2 || formatCalls.length !== 2 || formatCalls[0][1] !== '1' || formatCalls[1][1] !== '0' ||
    supportedAt < 0 || !(supportedAt < formatCalls[0].index && formatCalls[0].index < mixFreedAt &&
      mixFreedAt < playbackGuards[0].index && playbackGuards[0].index < formatCalls[1].index &&
      formatCalls[1].index < playbackGuards[1].index) || playbackGuards[0][1] !== 'pClosestMatch' || playbackGuards[1][1] !== 'pwfx')
  throw new Error('Playback format report must open the closest-first branch (1) and the mix branch (0), before their Initialize');
// Unconditionally: each report is the first statement of its branch (comments are already stripped here).
const supportedHead = '->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED, pwfx, &pClosestMatch) == S_FALSE && pClosestMatch != NULL)';
const elseAt = playbackBody.lastIndexOf('else', formatCalls[1].index);
if (!/^\s*\{\s*$/.test(playbackBody.slice(supportedAt + supportedHead.length, formatCalls[0].index)) ||
    elseAt < 0 || !/^else\s*\{\s*$/.test(playbackBody.slice(elseAt, formatCalls[1].index)))
  throw new Error('Playback format report must be the first statement of its branch');
const releases = [...setup.matchAll(/\bCoTaskMemFree\(pClosestMatch\);/g)];
requireHook(releases.length === 1 && /^\s*$/.test(setup.slice(releases[0].index + releases[0][0].length, hookStart)),
  'must directly follow the single CoTaskMemFree(pClosestMatch);');
const failures = [...setup.matchAll(/if\s*\(\s*FAILED\(hr\)\s*\)\s*\{\s*if\s*\(\s*hr\s*==\s*AUDCLNT_E_DEVICE_IN_USE\s*\|\|\s*hr\s*==\s*AUDCLNT_E_UNSUPPORTED_FORMAT\s*\)\s*cast_handle->playbackDeviceIsUnavailable\s*=\s*TRUE\s*;/g)];
requireHook(failures.length === 1 && failures[0].index < playback.end && /^\s*$/.test(setup.slice(hookEnd, failures[0].index)),
  'must directly precede the failure branch that marks the playback device unavailable');
const format = stripComments(fs.readFileSync(path.join(root, 'src/audio_format.cpp'), 'utf8'));
for (const [channels, masks] of [[2, ['0x3']], [4, ['0x33']], [6, ['0x3f', '0x60f']], [8, ['0x63f']]]) {
  const expected = `case ${channels}: return ${masks.map(mask => `mask == ${mask}`).join(' || ')};`;
  if (!format.includes(expected)) throw new Error(`Unsupported or ambiguous ${channels}-channel layout accepted`);
}
if (!format.includes('default: return false;') ||
    !format.includes('extended->Samples.wValidBitsPerSample != 32') ||
    !format.includes('format->nChannels == 2 && format->cbSize == 0'))
  throw new Error('Float representation/layout must fail closed');
for (const field of ['wFormatTag', 'nChannels', 'nSamplesPerSec', 'nAvgBytesPerSec', 'nBlockAlign', 'wBitsPerSample', 'cbSize']) {
  if (!format.includes(`format->${field} == cached.${field}`)) throw new Error(`Cached WASAPI ${field} comparison absent`);
}
console.log('Upstream patch application verified.');
