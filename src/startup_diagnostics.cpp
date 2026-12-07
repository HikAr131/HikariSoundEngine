// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#include "startup_diagnostics.h"
#include "hikari_upstream_hooks.h"
#include <algorithm>
#include <cstdio>
#include <exception>
#include <iterator>
#include <system_error>

namespace hikari {
namespace {
thread_local StartupDiagnostics* activeEnumerationDiagnostics = nullptr;
struct StepText { StartupStep step; const char* name; const char* stage; const char* code; };
#define STARTUP_STEP(name, stage, code) {StartupStep::name, #name, stage, code}
constexpr StepText steps[] = {
    STARTUP_STEP(ownership, "ownership", "INSTANCE_OWNERSHIP_FAILED"),
    STARTUP_STEP(stopEvent, "stop_event", "STOP_EVENT_FAILED"),
    STARTUP_STEP(savedState, "saved_state", "SAVED_STATE_FAILED"),
    STARTUP_STEP(pipe, "pipe", "PIPE_SETUP_FAILED"),
    STARTUP_STEP(stateWrite, "state_write", "STATE_WRITE_FAILED"),
    STARTUP_STEP(guardianEvent, "guardian", "GUARD_EVENT_FAILED"),
    STARTUP_STEP(guardianLaunch, "guardian", "GUARD_LAUNCH_FAILED"),
    STARTUP_STEP(guardianWait, "guardian", "GUARD_HANDSHAKE_FAILED"),
    STARTUP_STEP(notificationsCreate, "notifications", "NOTIFICATION_CREATE_FAILED"),
    STARTUP_STEP(notificationsRegister, "notifications", "NOTIFICATION_REGISTER_FAILED"),
    STARTUP_STEP(outputRefresh, "output", "OUTPUT_ENUMERATION_FAILED"),
    STARTUP_STEP(outputEndpoint, "output", "OUTPUT_ENDPOINT_UNAVAILABLE"),
    STARTUP_STEP(outputVolume, "output", "OUTPUT_VOLUME_UNAVAILABLE"),
    STARTUP_STEP(recoveryRestore, "recovery", "RECOVERY_RESTORE_FAILED"),
    STARTUP_STEP(recoverySnapshot, "recovery", "RECOVERY_SNAPSHOT_FAILED"),
    STARTUP_STEP(recoveryWrite, "recovery", "RECOVERY_COMMIT_FAILED"),
    STARTUP_STEP(dspCreate, "dsp", "DSP_CREATE_FAILED"),
    STARTUP_STEP(dspApply, "dsp", "DSP_PARAMETERS_FAILED"),
    STARTUP_STEP(dspFormat, "dsp", "DSP_FORMAT_FAILED"),
    STARTUP_STEP(audioInitialize, "audio", "AUDIO_INITIALIZE_FAILED"),
    STARTUP_STEP(outputSelection, "output", "OUTPUT_SELECTION_FAILED"),
    STARTUP_STEP(bufferInitialize, "buffer", "BUFFER_INITIALIZE_FAILED"),
    STARTUP_STEP(sessionClass, "session", "SESSION_CLASS_FAILED"),
    STARTUP_STEP(sessionWindow, "session", "SESSION_WINDOW_FAILED"),
    STARTUP_STEP(enumerationCreate, "enumeration", "ENUMERATOR_CREATE_FAILED"),
    STARTUP_STEP(enumerationList, "enumeration", "ENDPOINT_ENUMERATION_FAILED"),
    STARTUP_STEP(enumerationCount, "enumeration", "ENDPOINT_COUNT_FAILED"),
    STARTUP_STEP(enumerationDefault, "enumeration", "DEFAULT_ENDPOINT_FAILED"),
    STARTUP_STEP(enumerationId, "enumeration", "ENDPOINT_ID_FAILED"),
    STARTUP_STEP(enumerationItem, "enumeration", "ENDPOINT_ITEM_FAILED"),
    STARTUP_STEP(enumerationProperties, "enumeration", "ENDPOINT_PROPERTIES_FAILED"),
    STARTUP_STEP(enumerationFormat, "enumeration", "ENDPOINT_FORMAT_FAILED"),
    STARTUP_STEP(enumerationState, "enumeration", "ENDPOINT_STATE_FAILED"),
    STARTUP_STEP(enumerationClassification, "enumeration", "ENDPOINT_CLASSIFICATION_FAILED")
};
#undef STARTUP_STEP
static_assert(std::size(steps) <= 64);
}
std::uint64_t diagnosticNowMs() noexcept { return GetTickCount64(); }
void writeDiagnosticDuration(const DiagnosticWriter& write, std::initializer_list<std::string_view> parts,
                             std::uint64_t elapsedMs) noexcept {
    try {
        if (!write) return;
        std::string line;
        for (auto part : parts) line += part;
        line += std::to_string(std::min<std::uint64_t>(elapsedMs, 9999999));
        line += "ms";
        write(line);
    } catch (...) {}
}
std::string startupFailureLine(StartupStep step, std::uint32_t nativeCode) {
    for (const auto& text : steps) if (text.step == step) {
        char number[11]{};
        std::snprintf(number, sizeof(number), "0x%08X", static_cast<unsigned>(nativeCode));
        return std::string("Startup failure ") + text.stage + " " + text.code + " " + number;
    }
    return {};
}
void StartupDiagnostics::finishStep() noexcept {
    if (complete_ || slowCount_ >= 12) return;
    const auto elapsed = clock_() - stepStartedMs_;
    if (elapsed < 2000) return;
    for (std::size_t i = 0; i < std::size(steps); ++i) {
        if (steps[i].step != step_) continue;
        const auto bit = std::uint64_t{1} << i;
        if (slowSteps_ & bit) return;
        slowSteps_ |= bit;
        ++slowCount_;
        writeDiagnosticDuration(write_, {"Startup slow ", steps[i].name, " "}, elapsed);
        return;
    }
}
void StartupDiagnostics::step(StartupStep value) noexcept {
    finishStep();
    step_ = value;
    stepStartedMs_ = clock_();
}
void StartupDiagnostics::preflight(std::uint64_t runStartedMs) noexcept {
    const auto now = clock_();
    const auto elapsed = now >= runStartedMs ? now - runStartedMs : 0;
    if (elapsed >= 2000 && slowCount_ < 12) {
        ++slowCount_;
        writeDiagnosticDuration(write_, {"Startup slow preflight "}, elapsed);
    }
    stepStartedMs_ = now;
}
void StartupDiagnostics::initialized(std::uint64_t runStartedMs) noexcept {
    const auto elapsed = clock_() - runStartedMs;
    if (elapsed >= 3000) writeDiagnosticDuration(write_, {"Startup took "}, elapsed);
}
void StartupDiagnostics::complete() noexcept {
    finishStep();
    complete_ = true;
}
void StartupDiagnostics::reportCurrentException() noexcept {
    std::uint32_t nativeCode = 0;
    try {
        const auto failure = std::current_exception();
        if (!failure) return;
        std::rethrow_exception(failure);
    } catch (const StartupNativeError& error) { nativeCode = error.nativeCode(); }
    catch (const std::system_error& error) { nativeCode = static_cast<std::uint32_t>(error.code().value()); }
    catch (...) {}
    try {
        const bool upstreamFailure = nativeCode == 0 && enumerationFailed_ &&
            (step_ == StartupStep::audioInitialize || step_ == StartupStep::outputSelection);
        const auto line = startupFailureLine(upstreamFailure ? enumerationStep_ : step_, upstreamFailure ? enumerationCode_ : nativeCode);
        if (!line.empty() && write_) write_(line);
    } catch (...) {}
}
StartupEnumerationScope::StartupEnumerationScope(StartupDiagnostics& diagnostics) noexcept : previous_(activeEnumerationDiagnostics) {
    activeEnumerationDiagnostics = &diagnostics;
}
StartupEnumerationScope::~StartupEnumerationScope() { activeEnumerationDiagnostics = previous_; }
}
void hikariBeginEnumeration() noexcept {
    if (hikari::activeEnumerationDiagnostics) hikari::activeEnumerationDiagnostics->beginEnumeration();
}
void hikariOnEnumerationFailure(int step, HRESULT result) noexcept {
    if (!hikari::activeEnumerationDiagnostics) return;
    using hikari::StartupStep;
    constexpr StartupStep steps[] = {StartupStep::enumerationCreate, StartupStep::enumerationList,
        StartupStep::enumerationCount, StartupStep::enumerationDefault, StartupStep::enumerationId,
        StartupStep::enumerationItem, StartupStep::enumerationProperties, StartupStep::enumerationFormat,
        StartupStep::enumerationState, StartupStep::enumerationClassification};
    if (step < 1 || step > static_cast<int>(sizeof(steps) / sizeof(*steps))) return;
    hikari::activeEnumerationDiagnostics->enumerationFailure(steps[step - 1], static_cast<std::uint32_t>(result));
}
