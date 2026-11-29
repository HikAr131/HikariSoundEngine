// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#include "lifecycle.h"
#include "audio_platform.h"
#include "json.h"
#include "runtime.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <stdexcept>
#include <type_traits>

namespace hikari {
// 282/3, 282/4: the constructor's fallback role records stored eConsole as false, so every start that found the
// virtual card already holding the default threw at the recovery snapshot. An enum must become a number first.
static_assert(!std::is_constructible_v<Json, ERole>, "an ERole must be converted to a number before it becomes Json");
static_assert(std::is_constructible_v<Json, unsigned>, "role numbers stay storable");
void runLifecycleTests() {
    auto check = [](bool value) { if (!value) throw std::runtime_error("Lifecycle test failed"); };
    PauseReasons pauses;
    check(pauses.set(PauseReasons::remote, true)); check(pauses.set(PauseReasons::locked, true));
    check(pauses.set(PauseReasons::locked, false)); check(pauses.set(PauseReasons::power, true));
    check(pauses.set(PauseReasons::remote, false)); check(!pauses.set(PauseReasons::power, false));
    unsigned defaultChanges = 0; std::wstring previousDefault;
    for (const auto* id : {L"a", L"a", L"virtual", L"virtual", L"a", L"a", L"virtual", L"a"})
        if (acceptDefaultChange(id, L"virtual", previousDefault)) ++defaultChanges;
    check(defaultChanges == 3);
    DefaultNotifications notifications;
    notifications.ownWrite(0, L"physical", 100);
    notifications.ownWrite(1, L"physical", 101);
    check(!notifications.accept(0, L"physical", L"virtual", 99));
    check(!notifications.accept(1, L"physical", L"virtual", 102));
    check(!notifications.accept(0, L"virtual", L"virtual", 200));
    check(notifications.accept(0, L"physical", L"virtual", 201));
    // The persistent callback can deliver another role or duplicate across a later tick.
    check(!notifications.accept(1, L"physical", L"virtual", 301));
    check(!notifications.accept(0, L"physical", L"virtual", 401));
    check(!notifications.accept(0, L"virtual", L"virtual", 500));
    check(notifications.accept(0, L"physical", L"virtual", 501));
    DefaultNotifications expired;
    expired.ownWrite(0, L"physical", 100);
    check(expired.accept(0, L"physical", L"virtual", 5101));
    DefaultNotifications roleSpecific;
    roleSpecific.ownWrite(1, L"physical", 100);
    check(roleSpecific.accept(0, L"physical", L"virtual", 101));
    check(!roleSpecific.accept(1, L"physical", L"virtual", 102));
    DefaultNotifications paused;
    paused.ownWrite(0, L"physical", 100);
    // Classification uses callback time, preserving ownership while a paused queue is delayed.
    check(!paused.accept(0, L"physical", L"virtual", 101));
    DefaultConflict conflict;
    check(!conflict.observe(100)); check(!conflict.observe(1000)); check(conflict.observe(2000));
    DefaultConflict aged;
    check(!aged.observe(1)); check(!aged.observe(10002)); check(!aged.observe(11000)); check(aged.observe(12000));
    for (bool clean : {false, true}) for (bool newer : {false, true}) for (bool debug : {false, true})
        check(shouldGuardRestore(clean, newer, debug) == (!clean && !newer));
    check(guardDecision(false, true, false, true, false, true) == GuardDecision::wait);
    check(guardDecision(false, true, true, true, false, true) == GuardDecision::retire);
    check(guardDecision(true, true, false, true, false, true) == GuardDecision::wait);
    check(guardDecision(true, true, false, false, false, true) == GuardDecision::restore);
    check(guardDecision(true, false, false, false, false, true) == GuardDecision::restore);
    check(guardDecision(true, false, false, false, true, true) == GuardDecision::done);
    check(guardDecision(true, false, false, false, false, false) == GuardDecision::done);
    check(canDispatchMutation(false, false)); check(!canDispatchMutation(true, false));
    check(!canDispatchMutation(false, true)); check(!canDispatchMutation(true, true));
    check(canDrainCommandQueue(false, false, false));
    check(!canDrainCommandQueue(true, false, false));
    check(!canDrainCommandQueue(false, true, false));
    check(!canDrainCommandQueue(false, false, true));
    check(requiresModeRecovery(true, false, true)); check(requiresModeRecovery(true, true, false));
    check(!requiresModeRecovery(true, false, false)); check(!requiresModeRecovery(true, true, true));
    check(!requiresModeRecovery(false, false, true)); check(!requiresModeRecovery(false, true, false));
    bool inheritedPending = true;
    unsigned restoreCalls = 0;
    check(completePendingRecovery(inheritedPending, [&] { ++restoreCalls; return true; }));
    check(!inheritedPending && restoreCalls == 1);
    check(completePendingRecovery(inheritedPending, [&] { ++restoreCalls; return true; }));
    check(restoreCalls == 1);
    bool failedPausedPending = true;
    check(!completePendingRecovery(failedPausedPending, [] { return false; }));
    check(failedPausedPending && guardDecision(true, false, false, false, false, failedPausedPending) == GuardDecision::restore);
    struct EndpointFixture {
        std::wstring id; bool virtualDevice, consoleDefault, multimediaDefault;
        float volume; bool muted, volumeKnown;
    };
    const std::vector<RecoveryRecord> oldRoles{{0, L"a", 0.3f, false}, {1, L"a", 0.3f, false}};
    const auto resumed = freshRecoverySnapshot(std::vector<EndpointFixture>{{L"a", false, true, true, 0.8f, true, true}}, L"a", oldRoles);
    check(resumed.roles.size() == 2 && resumed.outputs.size() == 1);
    check(std::abs(resumed.roles[0].volume - 0.8f) < 0.00001f && resumed.roles[0].muted);
    check(std::abs(resumed.outputs[0].volume - 0.8f) < 0.00001f && resumed.outputs[0].muted);
    const auto changedDefault = freshRecoverySnapshot(std::vector<EndpointFixture>{
        {L"a", false, false, false, 0.6f, false, true}, {L"b", false, true, true, 0.8f, false, true}}, L"a", oldRoles);
    check(changedDefault.roles[0].id == L"b" && changedDefault.roles[1].id == L"b");
    check(changedDefault.outputs[0].id == L"a" && std::abs(changedDefault.outputs[0].volume - 0.6f) < 0.00001f);
    const auto hinted = freshRecoverySnapshot(std::vector<EndpointFixture>{
        {L"virtual", true, true, true, 1.0f, false, true}, {L"a", false, false, false, 0.8f, false, true}}, L"a", oldRoles);
    check(hinted.roles[0].id == L"a" && std::abs(hinted.roles[0].volume - 0.8f) < 0.00001f);
    check(launchHintFresh(1000, 61000)); check(!launchHintFresh(1000, 61001)); check(!launchHintFresh(1001, 1000));
    // The constructor's records for a start that found the virtual card holding both defaults: both media roles, as
    // numbers, to the device known from before; the snapshot then records both roles from them.
    Endpoint speakers; speakers.id = L"speakers"; speakers.volume = 0.4f; speakers.muted = true; speakers.volumeKnown = true;
    std::vector<RecoveryRecord> fallback;
    for (const auto& record : fallbackRoleRecords(speakers)) {
        const auto saved = Json::parse(record.stringify());
        fallback.push_back({static_cast<unsigned>(saved.at("role").asNumber()), wide(saved.at("id").asString()),
            static_cast<float>(saved.at("volume").asNumber()), saved.at("muted").asBool()});
    }
    check(fallback.size() == 2 && fallback[0].role == eConsole && fallback[1].role == eMultimedia && fallback[1].muted);
    const auto fromFallback = freshRecoverySnapshot(std::vector<EndpointFixture>{
        {L"virtual", true, true, true, 1.0f, false, true}, {L"speakers", false, false, false, 0.4f, true, true}}, L"speakers", fallback);
    check(fromFallback.roles.size() == 2 && fromFallback.roles[0].id == L"speakers" && fromFallback.roles[1].id == L"speakers");
    // A device picked in Windows while the card held the default replaces both media records with its own level
    // (Windows moves console and multimedia together, and only the first notification of the two gets through); the
    // card itself, an unreadable level, the communications role and a repeat of the recorded device change nothing.
    auto restore = fallbackRoleRecords(speakers);
    const Json::Array noOutputs;
    Endpoint headset; headset.id = L"headset"; headset.volume = 0.7f; headset.muted = false; headset.volumeKnown = true;
    auto recordOf = [&](const Json::Array& records, unsigned role) { for (const auto& r : records) if (r.at("role").asNumber() == role) return r; return Json(); };
    for (unsigned role : {static_cast<unsigned>(eConsole), static_cast<unsigned>(eMultimedia)}) {
        auto picked = fallbackRoleRecords(speakers);
        check(adoptChosenDefault(picked, noOutputs, role, headset) && picked.size() == 2);
        for (unsigned media : {static_cast<unsigned>(eConsole), static_cast<unsigned>(eMultimedia)})
            check(recordOf(picked, media).at("id").asString() == "headset" && std::abs(recordOf(picked, media).at("volume").asNumber() - 0.7) < 0.00001 &&
                !recordOf(picked, media).at("muted").asBool());
    }
    check(adoptChosenDefault(restore, noOutputs, eConsole, headset) && !adoptChosenDefault(restore, noOutputs, eConsole, headset) && !adoptChosenDefault(restore, noOutputs, eMultimedia, headset));
    Endpoint card = headset; card.id = L"card"; card.virtualDevice = true;
    Endpoint unread = headset; unread.id = L"unread"; unread.volumeKnown = false;
    Endpoint loud = headset; loud.id = L"loud"; loud.volume = 1.5f;
    const auto before = Json(restore).stringify();
    check(!adoptChosenDefault(restore, noOutputs, eConsole, card) && !adoptChosenDefault(restore, noOutputs, eConsole, unread) &&
        !adoptChosenDefault(restore, noOutputs, eConsole, loud) && !adoptChosenDefault(restore, noOutputs, eCommunications, speakers));
    check(Json(restore).stringify() == before);
    // Picking the first device again goes back to it with its own level; a missing media record is added, never more than two.
    check(adoptChosenDefault(restore, noOutputs, eMultimedia, speakers) && recordOf(restore, eConsole).at("id").asString() == "speakers" &&
        recordOf(restore, eMultimedia).at("id").asString() == "speakers" &&
        std::abs(recordOf(restore, eConsole).at("volume").asNumber() - 0.4) < 0.00001 && recordOf(restore, eConsole).at("muted").asBool());
    Json::Array single{restore[0]};
    check(adoptChosenDefault(single, noOutputs, eConsole, headset) && single.size() == 2 &&
        recordOf(single, eConsole).at("id").asString() == "headset" && recordOf(single, eMultimedia).at("id").asString() == "headset");
    // A device the engine already plays to carries the card's level by now; the level saved before the engine first
    // played to it is the one recorded, not the level read now.
    Json::Array outputs{Json::object({{"id", "headset"}, {"volume", 0.15}, {"muted", true}})};
    auto fixed = fallbackRoleRecords(speakers);
    Endpoint synced = headset; synced.volume = 0.8f; synced.muted = false;
    check(adoptChosenDefault(fixed, outputs, eConsole, synced));
    for (unsigned media : {static_cast<unsigned>(eConsole), static_cast<unsigned>(eMultimedia)})
        check(std::abs(recordOf(fixed, media).at("volume").asNumber() - 0.15) < 0.00001 && recordOf(fixed, media).at("muted").asBool());
    // With that saved level, a level that cannot be read now does not stop the device from being recorded.
    auto unreadable = fallbackRoleRecords(speakers);
    Endpoint unreadNow = headset; unreadNow.volumeKnown = false;
    check(adoptChosenDefault(unreadable, outputs, eMultimedia, unreadNow) &&
        std::abs(recordOf(unreadable, eConsole).at("volume").asNumber() - 0.15) < 0.00001);
    // What the guard restores from must still validate as two numeric media roles.
    for (const auto& record : restore) {
        const auto saved = Json::parse(record.stringify());
        check(saved.at("role").asNumber() == eConsole || saved.at("role").asNumber() == eMultimedia);
    }
    check(chooseOutput({L"a", L"b"}, {L"gone", L"b"}, {}) == L"b");
    check(chooseOutput({L"a"}, {L"b", L"a"}, L"b").empty());
    check(chooseOutput({L"a", L"b"}, {L"b", L"a"}, L"a") == L"a");
    check(chooseOutput({}, {L"b"}, {}).empty());
}
}
