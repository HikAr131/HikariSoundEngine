// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#include "runtime_diagnostics.h"
#include <algorithm>
#include <iterator>

namespace hikari {
namespace {
constexpr std::string_view activities[] = {
    "initialize", "messages", "queue", "tick", "status", "broadcast", "wait", "shutdown",
    "dispatch-other", "dispatch-hello", "dispatch-status", "dispatch-devices", "dispatch-subscribe",
    "dispatch-apply", "dispatch-set-output", "dispatch-set-buffer", "dispatch-quit"
};
constexpr std::string_view reasons[] = {"", "playback-report-pending", "upstream-playback-unavailable", "virtual-default-pending"};
static_assert(std::size(activities) == static_cast<std::size_t>(MainActivity::count) && std::size(activities) <= 256);
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

std::uint64_t activityStamp(MainActivity activity, std::uint64_t nowMs) noexcept {
    // One atomic snapshot keeps the timestamp and activity together across threads.
    return (nowMs << 8) | static_cast<std::uint64_t>(activity);
}
std::string_view safeCommand(std::string_view cmd) noexcept {
    const auto lower = [](char c) { return c >= 'a' && c <= 'z'; };
    if (cmd.empty() || cmd.size() > 24 || !lower(cmd.front()) ||
        !std::all_of(cmd.begin() + 1, cmd.end(), [&](char c) { return lower(c) || c == '-'; })) return "other";
    return cmd;
}
}

StartingReason startingReason(bool starting, bool audioRunning, bool outputInitialized,
    bool upstreamParked, bool virtualIsDefault, bool noDefaultSwitch) noexcept {
    if (!starting || !audioRunning) return StartingReason::none;
    if (!outputInitialized) return StartingReason::playbackReportPending;
    if (upstreamParked) return StartingReason::upstreamPlaybackUnavailable;
    if (!virtualIsDefault && !noDefaultSwitch) return StartingReason::virtualDefaultPending;
    return StartingReason::none;
}

RuntimeDiagnostics::RuntimeDiagnostics(DiagnosticWriter write, std::uint64_t runStartedMs, DiagnosticClock clock)
    : write_(std::move(write)), clock_(clock), activity_(activityStamp(MainActivity::initialize, runStartedMs)) {}

void RuntimeDiagnostics::enter(MainActivity activity) noexcept {
    activity_.store(activityStamp(activity, clock_()), std::memory_order_relaxed);
}
void RuntimeDiagnostics::enterDispatch(std::string_view cmd) noexcept {
    constexpr std::size_t first = static_cast<std::size_t>(MainActivity::dispatchOther) + 1;
    for (std::size_t i = first; i < std::size(activities); ++i) {
        if (activities[i].substr(sizeof("dispatch-") - 1) == cmd) {
            enter(static_cast<MainActivity>(i));
            return;
        }
    }
    enter(MainActivity::dispatchOther);
}
void RuntimeDiagnostics::requestTimedOut(std::string_view cmd) noexcept {
    const auto stamp = activity_.load(std::memory_order_relaxed);
    const auto activity = static_cast<std::size_t>(stamp & 0xff);
    const auto now = clock_();
    try {
        std::lock_guard<std::mutex> lock(timeoutMutex_);
        auto& last = lastTimeout_[activity];
        if (timeoutCount_ >= 20 || (last && (now <= *last || now - *last < 60000))) return;
        last = now;
        ++timeoutCount_;
    } catch (...) { return; }
    const auto since = stamp >> 8;
    writeDiagnosticDuration(write_, {"Request timed out ", safeCommand(cmd), " main=", activities[activity], " "},
                            now >= since ? now - since : 0);
}
void RuntimeDiagnostics::beginStarting() noexcept {
    if (!startingSince_) startingSince_ = clock_();
}
void RuntimeDiagnostics::observeStarting(StartingReason reason) noexcept {
    if (reason == StartingReason::none) {
        startingSince_.reset();
        loggedReason_ = StartingReason::none;
        return;
    }
    beginStarting();
    const auto elapsed = clock_() - *startingSince_;
    if (elapsed < 5000 || reason == loggedReason_ || startingCount_ >= 8) return;
    ++startingCount_;
    loggedReason_ = reason;
    writeDiagnosticDuration(write_, {"Still starting ", reasons[static_cast<std::size_t>(reason)], " "}, elapsed);
}
}
