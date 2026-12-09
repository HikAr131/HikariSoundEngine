// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
const root = path.resolve(import.meta.dirname, '..');
const upstream = path.join(root, 'upstream/fxsound-app');
const stage = path.join(root, 'plan/patch-generation');
fs.mkdirSync(stage, {recursive:true});
fs.mkdirSync(path.join(root, 'patches'), {recursive:true});
const changes = new Map();
function modify(file, transform, date = '2026-10-04') {
  const original = fs.readFileSync(path.join(upstream, file), 'utf8');
  const eol = original.includes('\r\n') ? '\r\n' : '\n';
  const transformed = transform(original.replaceAll('\r\n', '\n'), '\n');
  const next = (`// Hikari modification ${date}: isolated headless host integration; see MODIFICATIONS.md.\n` + transformed).replaceAll('\n', eol);
  if (next === original) throw new Error(`Unchanged patch: ${file}`);
  changes.set(file, {original, next});
}
function replaceOne(text, oldText, nextText) {
  if (!text.includes(oldText)) throw new Error(`Missing patch anchor: ${oldText}`);
  return text.replace(oldText, nextText);
}
modify('dsp/DfxDspPrivate.cpp', text => {
  text = text.replaceAll('L"DFX"', 'L"Hikari1U\\\\SoundEngine"');
  text = replaceOne(text, '#include "u_DfxDsp.h"', '#include <stdexcept>\n#include "u_DfxDsp.h"');
  text = replaceOne(text, 'dfxp_handle_ = NULL;', 'dfxp_handle_ = NULL;\n\tpreset_list_handle_ = NULL;');
  return replaceOne(text, 'MessageBox(NULL, L"TTEST", L"TEST", MB_OK);', 'throw std::runtime_error("DfxDsp initialization failed");');
});
modify('audiopassthru/src/sndDevices/sndDevicesReg.cpp', text => text.replaceAll('L"DFX"', 'L"Hikari1U\\\\SoundEngine"'));
for (const file of ['dsp/ptutil/include/codedefs.h','audiopassthru/include/codedefs.h']) modify(file, text => {
  return '#include "hikari_upstream_logging.h"\n' + text.replace(/MessageBoxW\([^;]+;/g, 'hikariLogUpstreamError(wcp_file);')
    .replace(/MessageBoxA\([^;]+;/g, 'hikariLogUpstreamErrorA(cp_file);');
});
modify('audiopassthru/src/operatingSystem/operatingSystem.cpp', text =>
  replaceOne(text, 'MessageBox(NULL, (LPCTSTR)lpDisplayBuf, TEXT("Error"), MB_OK);', 'hikariLogUpstreamError((LPCTSTR)lpDisplayBuf);'));
modify('audiopassthru/src/sndDevices/sndDevicesInit.cpp', text =>
  replaceOne(text, '#include "BladeMP3EncDLL.h"', '// Unused MP3 encoder header excluded from the headless host.'));
modify('audiopassthru/src/AudioPassthru/AudioPassthruPrivate.cpp', text => {
  text = replaceOne(text, '#include "u_AudioPassthru.h"', '#include "hikari_upstream_hooks.h"\n#include "u_AudioPassthru.h"');
  const start = text.indexOf('\t\t\tif (p_dfx_dsp_->setSignalFormat(');
  const end = text.indexOf('\n\t\t\t// 2016-08-25:', start);
  if (start < 0 || end < 0) throw new Error('Missing DSP format call anchors');
  text = text.slice(0,start) + text.slice(end);
  return replaceOne(text,
    'p_dfx_dsp_->processAudio((short int *)fp_buffer, (short int *)fp_buffer, numSampleSets, i_check_for_duplicate_buffers);',
    'hikariProcessAudio(p_dfx_dsp_, fp_buffer, numSampleSets, pwfx->wBitsPerSample, pwfx->nChannels, pwfx->nSamplesPerSec, i_valid_bits, i_check_for_duplicate_buffers);');
});
modify('audiopassthru/src/sndDevices/sndDevicesSet.cpp', text => {
  text = replaceOne(text, '#include "codedefs.h"', '#include "hikari_upstream_hooks.h"\n#include "codedefs.h"');
  text = replaceOne(text, 'case SND_DEVICES_DEFAULT :',
    'case SND_DEVICES_DEFAULT :\n' +
    '\t\tif (!hikariAllowDefaultSwitch(cast_handle->pwszID[device_index_num])) return OKAY;\n' +
    '\t\t{\n' +
    '\t\t\t// Skip redundant default writes when eRender/eConsole already points to the target endpoint.\n' +
    '\t\t\tbool hikariAlreadyDefault = false;\n' +
    '\t\t\tIMMDeviceEnumerator *pEnumerator = NULL;\n' +
    '\t\t\tif (cast_handle->pwszID[device_index_num][0] != L\'\\0\' &&\n' +
    '\t\t\t\tSUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL,\n' +
    '\t\t\t\t\t__uuidof(IMMDeviceEnumerator), (LPVOID *)&pEnumerator)) &&\n' +
    '\t\t\t\tpEnumerator != NULL)\n' +
    '\t\t\t{\n' +
    '\t\t\t\tIMMDevice *pDefaultDevice = NULL;\n' +
    '\t\t\t\tif (SUCCEEDED(pEnumerator->GetDefaultAudioEndpoint(eRender, reserved, &pDefaultDevice)) &&\n' +
    '\t\t\t\t\tpDefaultDevice != NULL)\n' +
    '\t\t\t\t{\n' +
    '\t\t\t\t\tLPWSTR pwszCurrentDefault = NULL;\n' +
    '\t\t\t\t\tif (SUCCEEDED(pDefaultDevice->GetId(&pwszCurrentDefault)) && pwszCurrentDefault != NULL)\n' +
    '\t\t\t\t\t{\n' +
    '\t\t\t\t\t\thikariAlreadyDefault = (_wcsicmp(pwszCurrentDefault, cast_handle->pwszID[device_index_num]) == 0);\n' +
    '\t\t\t\t\t\tCoTaskMemFree(pwszCurrentDefault);\n' +
    '\t\t\t\t\t}\n' +
    '\t\t\t\t\tpDefaultDevice->Release();\n' +
    '\t\t\t\t}\n' +
    '\t\t\t\tpEnumerator->Release();\n' +
    '\t\t\t}\n' +
    '\t\t\tif (hikariAlreadyDefault)\n' +
    '\t\t\t{\n' +
    '\t\t\t\tcast_handle->priorDefaultDeviceNum = cast_handle->defaultDeviceNum;\n' +
    '\t\t\t\tcast_handle->defaultDeviceNum = device_index_num;\n' +
    '\t\t\t\treturn OKAY;\n' +
    '\t\t\t}\n' +
    '\t\t}');
  return replaceOne(text,
    '\t// TRUE -> OEM default format, FALSE-> current format.\n' +
    '\thr = pPolicyConfigVista->GetDeviceFormat(cast_handle->pwszID[cast_handle->dfxDeviceNum], FALSE, &pwfx );\n' +
    '\tif (FAILED(hr))\n' +
    '\t{\n' +
    '\t\t*ip_resultFlag = SND_DEVICES_DEVICE_GET_FORMAT_FAILED;\n' +
    '\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_DEVICE_GET_FORMAT_FAILED);\n' +
    '\t}\n\n' +
    '\tif( i_sampRateFlag == SND_DEVICES_DFX_SAMP_FREQ_44_1 )\n' +
    '\t\tpwfx->Format.nSamplesPerSec = 44100;\n' +
    '\telse\n' +
    '\t\tpwfx->Format.nSamplesPerSec = 48000;\n\n' +
    '\tpwfx->Format.nChannels = iNumChannels;\n\n' +
    '\tpwfx->Format.nBlockAlign = iNumChannels * pwfx->Format.wBitsPerSample/8;\n\n' +
    '\tpwfx->Format.nAvgBytesPerSec = pwfx->Format.nSamplesPerSec * pwfx->Format.nBlockAlign;\n\n' +
    '\tif( iNumChannels == 2 )\n' +
    '\t\tpwfx->dwChannelMask = 3;\t\t// Set both stereo channels on\n' +
    '\telse if( iNumChannels == 6 )\n' +
    '\t\tpwfx->dwChannelMask = 1551;\t// Seems like for 5.1 channel mask should be 63. But card originally in\n' +
    '\t\t\t\t\t\t\t\t\t\t\t\t// 5.1 would come in with mask of 1551. Setting to 63 causes error.\n' +
    '\telse\n' +
    '\t\tpwfx->dwChannelMask = 1599;\t// As in 5.1 case, channel mask has to be different than you would expect.',
    '\t// TRUE -> OEM default format, FALSE-> current format.\n' +
    '\tpwfx = NULL;\n' +
    '\thr = pPolicyConfigVista->GetDeviceFormat(cast_handle->pwszID[cast_handle->dfxDeviceNum], FALSE, &pwfx );\n' +
    '\tif (FAILED(hr) || pwfx == NULL)\n' +
    '\t{\n' +
    '\t\t*ip_resultFlag = SND_DEVICES_DEVICE_GET_FORMAT_FAILED;\n' +
    '\t\tpPolicyConfigVista->Release();\n' +
    '\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_DEVICE_GET_FORMAT_FAILED);\n' +
    '\t}\n\n' +
    '\t// Skip redundant format writes when every field this function sets already matches.\n' +
    '\tconst DWORD hikariTargetSamplesPerSec = (i_sampRateFlag == SND_DEVICES_DFX_SAMP_FREQ_44_1) ? 44100 : 48000;\n' +
    '\tconst WORD hikariTargetChannels = static_cast<WORD>(iNumChannels);\n' +
    '\tconst WORD hikariTargetBlockAlign = static_cast<WORD>(iNumChannels * pwfx->Format.wBitsPerSample / 8);\n' +
    '\tconst DWORD hikariTargetAvgBytesPerSec = hikariTargetSamplesPerSec * hikariTargetBlockAlign;\n' +
    '\tconst DWORD hikariTargetChannelMask = (iNumChannels == 2) ? 3 : ((iNumChannels == 6) ? 1551 : 1599);\n' +
    '\tconst bool hikariHasExtensibleMask =\n' +
    '\t\tpwfx->Format.wFormatTag == WAVE_FORMAT_EXTENSIBLE &&\n' +
    '\t\tpwfx->Format.cbSize >= (sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX));\n' +
    '\tif (hikariHasExtensibleMask &&\n' +
    '\t\tpwfx->Format.wBitsPerSample > 0 &&\n' +
    '\t\t(pwfx->Format.wBitsPerSample % 8) == 0 &&\n' +
    '\t\tpwfx->Format.nSamplesPerSec == hikariTargetSamplesPerSec &&\n' +
    '\t\tpwfx->Format.nChannels == hikariTargetChannels &&\n' +
    '\t\tpwfx->Format.nBlockAlign == hikariTargetBlockAlign &&\n' +
    '\t\tpwfx->Format.nAvgBytesPerSec == hikariTargetAvgBytesPerSec &&\n' +
    '\t\tpwfx->dwChannelMask == hikariTargetChannelMask)\n' +
    '\t{\n' +
    '\t\tCoTaskMemFree(pwfx);\n' +
    '\t\tpPolicyConfigVista->Release();\n' +
    '\t\treturn(OKAY);\n' +
    '\t}\n\n' +
    '\tpwfx->Format.nSamplesPerSec = hikariTargetSamplesPerSec;\n\n' +
    '\tpwfx->Format.nChannels = hikariTargetChannels;\n\n' +
    '\tpwfx->Format.nBlockAlign = hikariTargetBlockAlign;\n\n' +
    '\tpwfx->Format.nAvgBytesPerSec = hikariTargetAvgBytesPerSec;\n\n' +
    '\tif (hikariHasExtensibleMask)\n' +
    '\t\tpwfx->dwChannelMask = hikariTargetChannelMask;');
});
modify('audiopassthru/src/sndDevices/sndDevicesSetupDevices.cpp', text => {
  text = replaceOne(text, '#include "codedefs.h"', '#include "hikari_upstream_hooks.h"\n#include "codedefs.h"');
  for (const kind of ['Capture', 'Playback']) {
    text = replaceOne(text, `cast_handle->wfx${kind} = *pwfx;`,
      'if (!hikariValidateAudioInitialization(pwfx, pwfx))\n\t{\n' +
      '\t\tCoTaskMemFree(pwfx);\n\t\t*ip_status = SND_DEVICES_AUDIO_CLIENT_INIT_FAILED;\n' +
      '\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_AUDIO_CLIENT_INIT_FAILED);\n\t}\n\t' +
      `cast_handle->wfx${kind} = *pwfx;`);
  }
  let calls = 0;
  text = text.replace(/hr = (cast_handle->pAudioClient(Capture|Playback))->Initialize\(([\s\S]*?)\);/g,
    (_, client, kind, args) => {
      ++calls;
      const actual = args.includes('pClosestMatch') ? 'pClosestMatch' : 'pwfx';
      return `hr = hikariValidateAudioInitialization(${actual}, &cast_handle->wfx${kind})\n` +
        `\t\t? ${client}->Initialize(${args}) : AUDCLNT_E_UNSUPPORTED_FORMAT;`;
    });
  if (calls !== 4) throw new Error(`Expected four WASAPI Initialize sites, found ${calls}`);
  // 2026-11-29: each playback branch reports its formats first, so a failure log names the branch and formats.
  for (const [comment, closestFirst] of [
    ['// Format is known to be unsupported — skip trying pwfx and go straight to closest match.', 1],
    ['// Format is supported (S_OK) or IsFormatSupported gave no match — try pwfx directly.', 0]])
    text = replaceOne(text, comment,
      `${comment}\n\t\thikariOnPlaybackFormats(pwfx, pClosestMatch, &cast_handle->wfxPlayback, ${closestFirst});`);
  const playbackRelease = 'CoTaskMemFree(pClosestMatch);';
  const releases = text.split(playbackRelease).length - 1;
  if (releases !== 1) throw new Error(`Expected one playback closest-match release, found ${releases}`);
  return text.replace(playbackRelease, `${playbackRelease}\n\thikariOnPlaybackInitializeResult(hr);`);
});
modify('audiopassthru/src/sndDevices/sndDevicesDeviceCallbacks.cpp', text => {
  text = replaceOne(text, '#include "codedefs.h"', '#include "hikari_upstream_hooks.h"\n#include "codedefs.h"');
  return replaceOne(text, '{  \n  struct sndDevicesHdlType *cast_handle;',
    '{  \n  hikariOnDefaultDeviceChanged(static_cast<int>(flow), static_cast<int>(role), pwstrDeviceId);\n  struct sndDevicesHdlType *cast_handle;');
});
modify('audiopassthru/src/sndDevices/sndDevicesImplementDeviceRules.cpp', text => {
  text = replaceOne(text, '#include "codedefs.h"', '#include "hikari_upstream_hooks.h"\n#include "codedefs.h"');
  return replaceOne(text, 'PlaybackDeviceIsSelected:  // Label to jump to when the playback device num has been determined.',
    'PlaybackDeviceIsSelected:  // Label to jump to when the playback device num has been determined.\n' +
    '\t{\n\t\twchar_t preferredOutput[PT_MAX_GENERIC_STRLEN] = {};\n' +
    '\t\tif (hikariGetPreferredOutput(preferredOutput, PT_MAX_GENERIC_STRLEN))\n\t\t{\n' +
    '\t\t\tint preferredIndex = SND_DEVICES_DEVICE_NOT_PRESENT;\n' +
    '\t\t\tif (sndDevices_UtilsGetIndexFromID(hp_sndDevices, preferredOutput, &preferredIndex) != OKAY) return NOT_OKAY;\n' +
    '\t\t\tif (preferredIndex == SND_DEVICES_DEVICE_NOT_PRESENT || preferredIndex == cast_handle->dfxDeviceNum)\n\t\t\t{\n' +
    '\t\t\t\t*ip_resultFlag = SND_DEVICES_DEVICE_NOT_PRESENT;\n' +
    '\t\t\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_DEVICE_NOT_PRESENT);\n\t\t\t}\n' +
    '\t\t\tcast_handle->playbackDeviceNum = preferredIndex;\n\t\t}\n\t}');
});
for (const file of ['audiopassthru/src/reg/regWithKeyname.cpp','audiopassthru/src/reg/regWithoutKeyname.cpp','audiopassthru/src/reg/regRecursiveDelete.cpp']) modify(file, text => {
  return replaceOne(text, '#include "codedefs.h"', '#include "hikari_upstream_hooks.h"\n#define RegCreateKeyExW hikariRegCreateKeyExW\n#define RegOpenKeyExW hikariRegOpenKeyExW\n#define RegDeleteKeyW hikariRegDeleteKeyW\n#include "codedefs.h"');
});
function writePatch(name, description) {
let patch = description + '\n';
for (const [file,{original,next}] of changes) {
  const before = path.join(stage,'before',file), after=path.join(stage,'after',file);
  fs.mkdirSync(path.dirname(before),{recursive:true}); fs.mkdirSync(path.dirname(after),{recursive:true});
  fs.writeFileSync(before,original); fs.writeFileSync(after,next);
  const result = spawnSync('git',['diff','--no-index','--no-ext-diff','--no-color','--',before,after],{encoding:'utf8',maxBuffer:32*1024*1024});
  if(result.status!==1) throw new Error(result.stderr || 'Patch generation failed');
  const lines=result.stdout.split('\n');
  lines[0]=`diff --git a/${file} b/${file}`;
  const minus=lines.findIndex(line=>line.startsWith('--- '));
  const plus=lines.findIndex(line=>line.startsWith('+++ '));
  lines[minus]=`--- a/${file}`; lines[plus]=`+++ b/${file}`;
  patch+=lines.join('\n');
}
fs.writeFileSync(path.join(root, 'patches', name), patch);
console.log(`Generated ${name} for ${changes.size} files; upstream tree remains untouched.`);
}
writePatch('01-headless-host.patch', '# Hikari upstream integration: isolated registry, headless failures, host DSP/default hooks.');
changes.clear();
modify('audiopassthru/src/sndDevices/sndDevices_GetAll.cpp', text => {
  text = replaceOne(text, '#include "codedefs.h"', '#include "hikari_upstream_hooks.h"\n#include "codedefs.h"');
  text = replaceOne(text, 'DEVICE_STATE_ACTIVE | DEVICE_STATE_UNPLUGGED', 'DEVICE_STATE_ACTIVE');
  text = replaceOne(text, 'if (cast_handle == NULL)\n\t\treturn(NOT_OKAY);',
    'if (cast_handle == NULL)\n\t\treturn(NOT_OKAY);\n\thikariBeginEnumeration();');
  for (const [status, step] of [['INSTANCE_CREATE_FAILED', 1], ['ENUMERATE_FAILED', 2], ['GETCOUNT_FAILED', 3],
    ['GET_AUDIOENDPOINT_FAILED', 4], ['GETID_FAILED', 5]]) {
    const previous = `if (FAILED(hr)) SND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_${status})`;
    if (!text.includes(previous)) throw new Error(`Missing enumeration failure anchor: ${status}`);
    text = text.replaceAll(previous, `if (FAILED(hr)) { hikariOnEnumerationFailure(${step}, hr); SND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_${status}); }`);
  }
  text = replaceOne(text, 'pDefaultDevice->GetId(&pwszIDdefault);', 'hr = pDefaultDevice->GetId(&pwszIDdefault);');
  text = replaceOne(text, 'CoTaskMemFree(pwszIDdefault);\n\t\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_GET_INDEXED_DEVICE_FAILED);',
    'CoTaskMemFree(pwszIDdefault);\n\t\t\thikariOnEnumerationFailure(6, hr);\n\t\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_GET_INDEXED_DEVICE_FAILED);');
  text = replaceOne(text, 'CoTaskMemFree(pwszIDdefault);\n\t\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_INSTANCE_CREATE_FAILED);',
    'CoTaskMemFree(pwszIDdefault);\n\t\t\thikariOnEnumerationFailure(7, hr);\n\t\t\tSND_DEVICES_SET_STATUS_AND_RETURN_OK(SND_DEVICES_INSTANCE_CREATE_FAILED);');
  text = replaceOne(text, 'if (sndDevicesGetFormatFromID(hp_sndDevices, cast_handle->pwszID[i], &wfx, &resultFlag) != OKAY)\n\t\t\t{',
    'if (sndDevicesGetFormatFromID(hp_sndDevices, cast_handle->pwszID[i], &wfx, &resultFlag) != OKAY)\n\t\t\t{\n\t\t\t\thikariOnEnumerationFailure(8, 0);');
  text = replaceOne(text, 'if (pstrCalcLocationOfStrInStr_Wide(cast_handle->deviceFriendlyName[i], SND_DEVICES_DFX_DEVICE_STRING,\n\t\t\t\t0, &i_found_start_location, &i_found_dfx_string) != OKAY)\n\t\t\t{',
    'if (pstrCalcLocationOfStrInStr_Wide(cast_handle->deviceFriendlyName[i], SND_DEVICES_DFX_DEVICE_STRING,\n\t\t\t\t0, &i_found_start_location, &i_found_dfx_string) != OKAY)\n\t\t\t{\n\t\t\t\thikariOnEnumerationFailure(10, 0);');
  text = replaceOne(text, 'hr = cast_handle->pAllDevices[i]->GetState(&cast_handle->deviceState[i]);\n\t\t\tif (FAILED(hr))\n\t\t\t{',
    'hr = cast_handle->pAllDevices[i]->GetState(&cast_handle->deviceState[i]);\n\t\t\tif (FAILED(hr))\n\t\t\t{\n\t\t\t\thikariOnEnumerationFailure(9, hr);');
  return text;
}, '2026-10-08');
modify('audiopassthru/src/sndDevices/sndDevicesReInit.cpp', text =>
  replaceOne(text, 'DEVICE_STATE_ACTIVE | DEVICE_STATE_UNPLUGGED', 'DEVICE_STATE_ACTIVE'), '2026-10-08');
writePatch('02-active-endpoint-enumeration.patch', '# Hikari active endpoint enumeration and private startup failure hooks.');
changes.clear();
modify('audiopassthru/src/sndDevices/sndDevicesDoCapture.cpp', text => {
  text = replaceOne(text, '#include "codedefs.h"', '#include "hikari_upstream_hooks.h"\n#include "codedefs.h"');
  text = replaceOne(text, '#ifdef _DEBUG\n\t\t\t\t\t&DevicePosition, &QPCPosition);\n#else\n\t\t\t\t\tNULL, NULL);\n#endif',
    '\t\t\t\t\t&hikariDevicePosition, NULL);');
  text = replaceOne(text, 'hr = cast_handle->pAudioCaptureLoopback->GetBuffer(',
    'UINT64 hikariDevicePosition = 0;\n\t\t\t\thr = cast_handle->pAudioCaptureLoopback->GetBuffer(');
  return replaceOne(text, 'fptr = (float *)(cast_handle->pDataPacketCapture);',
    'hikariOnCapturePacket(static_cast<int>(cast_handle->capturedFramesCount), static_cast<int>(cast_handle->numCaptureFramesAvailable), flags, hikariDevicePosition);\n' +
    '\t\t\t\tfptr = (float *)(cast_handle->pDataPacketCapture);');
}, '2026-11-24');
writePatch('03-capture-gap.patch', '# Hikari capture gap report: tells the host how many frames were lost in front of a packet.');
changes.clear();
modify('audiopassthru/include/u_AudioPassthru.h', text => '#include "hikari_upstream_hooks.h"\n' +
  replaceOne(text, 'class AudioPassthruPrivate\n{\npublic:', 'class AudioPassthruPrivate\n{\npublic:\n' +
    '\t// False while the worker could not be stopped in time and therefore still uses this object.\n' +
    '\tbool hikariWorkerStopped()\n\t{\n\t\tint timedOut = IS_FALSE;\n' +
    '\t\tif (killProcessingThread(&timedOut) == OKAY && !timedOut) return true;\n' +
    '\t\thikariOnWorkerStuck(hProcessingThread_);\n\t\treturn false;\n\t}'), '2026-11-24');
modify('audiopassthru/src/AudioPassthru/AudioPassthru.cpp', text => {
  return replaceOne(text, '\tdelete data_;',
    '\t// A worker that still runs on this object ends by itself; freeing it here would pull the memory from under it.\n' +
    '\tif (data_ != NULL && !data_->hikariWorkerStopped()) return;\n\tdelete data_;');
}, '2026-11-24');
writePatch('04-worker-shutdown.patch', '# Hikari worker shutdown: an object whose worker did not stop in time is never freed.');
