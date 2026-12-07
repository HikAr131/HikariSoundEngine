// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#pragma once
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace hikari {
using DiagnosticClock = std::uint64_t (*)() noexcept;
using DiagnosticWriter = std::function<void(const std::string&)>;
std::uint64_t diagnosticNowMs() noexcept;
void writeDiagnosticDuration(const DiagnosticWriter& write, std::initializer_list<std::string_view> parts,
                             std::uint64_t elapsedMs) noexcept;

enum class StartupStep {
    ownership, stopEvent, savedState, pipe, stateWrite,
    guardianEvent, guardianLaunch, guardianWait,
    notificationsCreate, notificationsRegister,
    outputRefresh, outputEndpoint, outputVolume,
    recoveryRestore, recoverySnapshot, recoveryWrite,
    dspCreate, dspApply, dspFormat, audioInitialize,
    outputSelection, bufferInitialize, sessionClass, sessionWindow,
    enumerationCreate, enumerationList, enumerationCount, enumerationDefault,
    enumerationId, enumerationItem, enumerationProperties, enumerationFormat,
    enumerationState, enumerationClassification
};
class StartupNativeError final : public std::runtime_error {
public:
    StartupNativeError(const char* message, std::uint32_t code) : std::runtime_error(message), code_(code) {}
    std::uint32_t nativeCode() const noexcept { return code_; }
private:
    std::uint32_t code_;
};
std::string startupFailureLine(StartupStep step, std::uint32_t nativeCode);
class StartupDiagnostics {
public:
    explicit StartupDiagnostics(DiagnosticWriter write, DiagnosticClock clock = diagnosticNowMs)
        : write_(std::move(write)), clock_(clock), stepStartedMs_(clock_()) {}
    void step(StartupStep value) noexcept;
    // The endpoint check and the FxSound check run before anything may be written; their time is logged once the log exists.
    void preflight(std::uint64_t runStartedMs) noexcept;
    void initialized(std::uint64_t runStartedMs) noexcept;
    void complete() noexcept;
    void beginEnumeration() noexcept { enumerationFailed_ = false; }
    void enumerationFailure(StartupStep step, std::uint32_t code) noexcept {
        enumerationStep_ = step; enumerationCode_ = code; enumerationFailed_ = true;
    }
    void report() noexcept { if (!complete_) { finishStep(); reportCurrentException(); } }
    template <class Operation> decltype(auto) run(Operation&& operation) {
        try { return std::forward<Operation>(operation)(); }
        catch (...) { report(); throw; }
    }
private:
    void finishStep() noexcept;
    void reportCurrentException() noexcept;
    DiagnosticWriter write_;
    DiagnosticClock clock_;
    std::uint64_t stepStartedMs_;
    std::uint64_t slowSteps_ = 0;
    unsigned slowCount_ = 0;
    StartupStep step_ = StartupStep::ownership;
    bool complete_ = false;
    StartupStep enumerationStep_ = StartupStep::enumerationCreate;
    std::uint32_t enumerationCode_ = 0;
    bool enumerationFailed_ = false;
};
class StartupEnumerationScope {
public:
    explicit StartupEnumerationScope(StartupDiagnostics&) noexcept;
    ~StartupEnumerationScope();
    StartupEnumerationScope(const StartupEnumerationScope&) = delete;
    StartupEnumerationScope& operator=(const StartupEnumerationScope&) = delete;
private:
    StartupDiagnostics* previous_;
};
void runStartupDiagnosticsTests();
}
