// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#pragma once
#include "startup_diagnostics.h"
#include <array>
#include <atomic>
#include <mutex>
#include <optional>

namespace hikari {
enum class MainActivity {
    initialize, messages, queue, tick, status, broadcast, wait, shutdown,
    dispatchOther, dispatchHello, dispatchStatus, dispatchDevices, dispatchSubscribe,
    dispatchApply, dispatchSetOutput, dispatchSetBuffer, dispatchQuit, count
};
enum class StartingReason { none, playbackReportPending, upstreamPlaybackUnavailable, virtualDefaultPending };

StartingReason startingReason(bool starting, bool audioRunning, bool outputInitialized,
    bool upstreamParked, bool virtualIsDefault, bool noDefaultSwitch) noexcept;

class RuntimeDiagnostics {
public:
    RuntimeDiagnostics(DiagnosticWriter write, std::uint64_t runStartedMs, DiagnosticClock clock = diagnosticNowMs);
    void enter(MainActivity activity) noexcept;
    void enterDispatch(std::string_view cmd) noexcept;
    void requestTimedOut(std::string_view cmd) noexcept;
    void beginStarting() noexcept;
    void observeStarting(StartingReason reason) noexcept;
private:
    DiagnosticWriter write_;
    DiagnosticClock clock_;
    std::atomic<std::uint64_t> activity_;
    std::mutex timeoutMutex_;
    std::array<std::optional<std::uint64_t>, static_cast<std::size_t>(MainActivity::count)> lastTimeout_{};
    unsigned timeoutCount_ = 0;
    std::optional<std::uint64_t> startingSince_;
    StartingReason loggedReason_ = StartingReason::none;
    unsigned startingCount_ = 0;
};
}
