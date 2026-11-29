// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#pragma once
#include "json.h"
#include <filesystem>
#include <memory>
#include <string>
class AudioPassthru;
namespace hikari {
struct RunOptions {
    std::filesystem::path dataDir;
    std::wstring captureId;
    std::wstring outputId;
    bool noDefaultSwitch = false;
};
struct Endpoint;
// Recovery role records for a start that found no real default (console and multimedia, both to this device).
Json::Array fallbackRoleRecords(const Endpoint& endpoint);
// A real device the user picked for a media role while the card held it becomes the recovery record of both media
// roles (Windows moves them together), with the level saved in outputVolumes if the engine has played to it; true when
// the records changed.
bool adoptChosenDefault(Json::Array& restore, const Json::Array& outputVolumes, unsigned role, const Endpoint& endpoint);
// Every engine audio object starts here: the upstream constructor leaves its mute flag unwritten.
std::unique_ptr<AudioPassthru> createAudioPassthru();
// True while an upstream worker that did not stop in time is still running; the upstream keeps one shared device
// state, so no new audio object may be created before it has ended.
bool audioWorkerStuck();
int runEngine(const RunOptions& options);
int runGuard(const RunOptions& options, unsigned long pid, const std::string& creation, const std::string& instance);
Json probeDevices();
Json helloResponse();
}
