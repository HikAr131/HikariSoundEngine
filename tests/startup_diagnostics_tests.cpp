// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#include "startup_diagnostics.h"
#include "hikari_upstream_hooks.h"
#include "output_recovery.h"
#include "runtime_diagnostics.h"
#include <algorithm>
#include <future>
#include <regex>
#include <system_error>
#include <vector>

namespace hikari {
namespace {
std::uint64_t nowMs = 0;
std::uint64_t fakeClock() noexcept { return nowMs; }
void check(bool value, const char* message) { if (!value) throw std::runtime_error(message); }

void runSlowStartupTests() {
    std::vector<std::string> rows;
    auto write = [&](const std::string& line) { rows.push_back(line); };
    nowMs = 100;
    StartupDiagnostics diagnostics(write, fakeClock);
    nowMs += 1999;
    diagnostics.step(StartupStep::audioInitialize);
    check(rows.empty(), "Slow startup emitted below 2000 ms");
    nowMs += 2000;
    diagnostics.step(StartupStep::audioInitialize);
    check(rows == std::vector<std::string>{"Startup slow audioInitialize 2000ms"}, "Slow startup missed the 2000 ms boundary");
    nowMs += 2000;
    diagnostics.step(StartupStep::sessionWindow);
    nowMs += 10000000;
    diagnostics.complete();
    diagnostics.step(StartupStep::pipe);
    nowMs += 2000;
    diagnostics.complete();
    check(rows.size() == 2 && rows.back() == "Startup slow sessionWindow 9999999ms", "Slow startup deduplication, completion or duration cap failed");

    const std::regex slowPattern(R"(^Startup slow [a-z][A-Za-z]{1,31} [0-9]{1,7}ms$)");
    for (int step = 0; step <= static_cast<int>(StartupStep::enumerationClassification); ++step) {
        rows.clear();
        StartupDiagnostics oneStep(write, fakeClock);
        oneStep.step(static_cast<StartupStep>(step));
        nowMs += 2000;
        oneStep.complete();
        check(rows.size() == 1 && std::regex_match(rows.front(), slowPattern), "A startup step name is missing or rejected by the whitelist");
        if (step == static_cast<int>(StartupStep::enumerationList))
            check(rows.front() == "Startup slow enumerationList 2000ms", "Enumeration step spelling changed");
    }
    rows.clear();
    StartupDiagnostics capped(write, fakeClock);
    for (int step = 0; step < 14; ++step) {
        capped.step(static_cast<StartupStep>(step));
        nowMs += 2000;
    }
    capped.complete();
    check(rows.size() == 12, "Slow startup exceeded the per-run limit");

    rows.clear();
    const auto quickStart = nowMs;
    nowMs += 1999;
    StartupDiagnostics quickPreflight(write, fakeClock);
    quickPreflight.preflight(quickStart);
    check(rows.empty(), "Preflight emitted below 2000 ms");
    const auto slowStart = nowMs;
    nowMs += 2500;
    StartupDiagnostics slowPreflight(write, fakeClock);
    slowPreflight.preflight(slowStart);
    check(rows == std::vector<std::string>{"Startup slow preflight 2500ms"} && std::regex_match(rows.front(), slowPattern),
        "Preflight time before the log existed was not reported");
    nowMs += 1000;
    slowPreflight.step(StartupStep::outputRefresh);
    check(rows.size() == 1, "Preflight time was counted again in the first step");

    rows.clear();
    StartupDiagnostics failing(write, fakeClock);
    failing.step(StartupStep::guardianWait);
    nowMs += 2500;
    try { throw StartupNativeError("Guard handshake failed", 5); } catch (...) { failing.report(); }
    try { throw StartupNativeError("Guard handshake failed", 5); } catch (...) { failing.report(); }
    check(!rows.empty() && rows.front() == "Startup slow guardianWait 2500ms" &&
        std::count(rows.begin(), rows.end(), std::string("Startup slow guardianWait 2500ms")) == 1,
        "A slow step that then failed was not reported once");

    rows.clear();
    const auto started = nowMs;
    nowMs += 2999;
    diagnostics.initialized(started);
    check(rows.empty(), "Startup total emitted below 3000 ms");
    ++nowMs;
    diagnostics.initialized(started);
    nowMs += 10000000;
    diagnostics.initialized(started);
    const std::regex totalPattern(R"(^Startup took [0-9]{1,7}ms$)");
    check(rows == std::vector<std::string>{"Startup took 3000ms", "Startup took 9999999ms"} &&
        std::regex_match(rows[0], totalPattern) && std::regex_match(rows[1], totalPattern), "Startup total threshold or formatting changed");
}

void runRequestTimeoutTests() {
    std::vector<std::string> rows;
    std::mutex rowsMutex;
    auto write = [&](const std::string& line) { std::lock_guard<std::mutex> lock(rowsMutex); rows.push_back(line); };
    nowMs = 0;
    RuntimeDiagnostics diagnostics(write, nowMs, fakeClock);
    nowMs = 4000;
    std::vector<std::future<void>> clients;
    for (int i = 0; i < 8; ++i)
        clients.push_back(std::async(std::launch::async, [&] { diagnostics.requestTimedOut("status"); }));
    for (auto& client : clients) client.get();
    check(rows == std::vector<std::string>{"Request timed out status main=initialize 4000ms"}, "Concurrent timeouts exceeded the activity limit");
    nowMs += 59999;
    diagnostics.requestTimedOut("hello");
    check(rows.size() == 1, "Timeout emitted inside the activity cooldown");
    diagnostics.enterDispatch("set-output");
    diagnostics.requestTimedOut("status");
    check(rows.size() == 2 && rows.back() == "Request timed out status main=dispatch-set-output 0ms", "Dispatch activity or independent cooldown missing");
    ++nowMs;
    diagnostics.enter(MainActivity::initialize);
    nowMs += 4000;
    diagnostics.requestTimedOut("status");
    check(rows.size() == 3 && rows.back() == "Request timed out status main=initialize 4000ms", "Timeout cooldown or activity restart failed");

    rows.clear();
    RuntimeDiagnostics capped(write, nowMs, fakeClock);
    const std::regex pattern(R"(^Request timed out [a-z][a-z-]{0,23} main=[a-z][a-z0-9-]{0,31} [0-9]{1,7}ms$)");
    for (int i = 0; i < static_cast<int>(MainActivity::count); ++i) {
        capped.enter(static_cast<MainActivity>(i));
        capped.requestTimedOut("a");
    }
    check(rows.size() == static_cast<std::size_t>(MainActivity::count), "An activity is missing a timeout line");
    for (int i = 0; i < 22; ++i) {
        nowMs += 60000;
        capped.requestTimedOut("status");
    }
    check(rows.size() == 20, "Request timeout exceeded the per-run limit");
    for (const auto& row : rows) check(std::regex_match(row, pattern), "Request timeout did not match the whitelist");

    rows.clear();
    RuntimeDiagnostics sanitizing(write, nowMs, fakeClock);
    sanitizing.enterDispatch("unknown-command");
    const std::string_view invalid[] = {"", "Status", "-status", "status2", "status\n", "foo/bar", "a\xc3\xa9",
        std::string_view("a\0b", 3), "abcdefghijklmnopqrstuvwxy"};
    for (auto cmd : invalid) {
        nowMs += 60000;
        sanitizing.requestTimedOut(cmd);
        check(rows.back().find("Request timed out other main=dispatch-other ") == 0, "Unsafe timeout command or activity leaked");
    }
    check(rows.size() == std::size(invalid), "Exact 60 s timeout cooldown failed");
    nowMs += 10000000;
    sanitizing.requestTimedOut("abcdefghijklmnopqrstuv-w");
    check(rows.back() == "Request timed out abcdefghijklmnopqrstuv-w main=dispatch-other 9999999ms" &&
        std::regex_match(rows.back(), pattern), "Maximum-length command or timeout duration cap failed");
}

void runStillStartingTests() {
    using Reason = StartingReason;
    check(startingReason(true, true, false, true, false, false) == Reason::playbackReportPending, "Missing playback report was misclassified");
    check(startingReason(true, true, true, true, false, false) == Reason::upstreamPlaybackUnavailable, "Unavailable upstream playback was misclassified");
    check(startingReason(true, true, true, false, false, false) == Reason::virtualDefaultPending, "Pending default switch was misclassified");
    check(startingReason(true, false, false, false, false, false) == Reason::none, "Unstarted audio emitted an output diagnostic");
    for (bool noDefaultSwitch : {false, true}) {
        bool virtualDefault = !noDefaultSwitch;
        const auto ready = outputReady(true, false, virtualDefault, noDefaultSwitch);
        const auto visible = visibleEngineState("starting", true, false, false, false, false, ready);
        check(visible == "ready" && startingReason(visible == "starting", true, true, false, virtualDefault, noDefaultSwitch) == Reason::none,
            "Ready without audio frames was diagnosed as starting");
    }
    for (int mode = 0; mode < 3; ++mode) {
        const auto visible = visibleEngineState("starting", true, false, mode == 0, mode == 1, mode == 2, false);
        check(startingReason(visible == "starting", true, false, true, false, false) == Reason::none,
            "Output failure, bypass or processing was diagnosed as starting");
    }

    std::vector<std::string> rows;
    nowMs = 100;
    RuntimeDiagnostics diagnostics([&](const std::string& line) { rows.push_back(line); }, nowMs, fakeClock);
    diagnostics.beginStarting();
    nowMs += 4999;
    diagnostics.observeStarting(Reason::playbackReportPending);
    check(rows.empty(), "Still starting emitted below 5000 ms");
    ++nowMs;
    diagnostics.observeStarting(Reason::playbackReportPending);
    diagnostics.observeStarting(Reason::playbackReportPending);
    nowMs += 100;
    diagnostics.observeStarting(Reason::upstreamPlaybackUnavailable);
    check(rows == std::vector<std::string>{"Still starting playback-report-pending 5000ms", "Still starting upstream-playback-unavailable 5100ms"},
        "Still starting threshold, repeated reason or reason change failed");
    diagnostics.observeStarting(Reason::none);
    diagnostics.beginStarting();
    nowMs += 4999;
    diagnostics.observeStarting(Reason::virtualDefaultPending);
    check(rows.size() == 2, "Still starting timer did not reset when leaving starting");
    nowMs += 10000000;
    diagnostics.observeStarting(Reason::virtualDefaultPending);
    check(rows.back() == "Still starting virtual-default-pending 9999999ms", "Still starting reason or duration cap failed");
    for (int i = 0; i < 10; ++i) {
        diagnostics.observeStarting(Reason::playbackReportPending);
        diagnostics.observeStarting(Reason::virtualDefaultPending);
    }
    const std::regex pattern(R"(^Still starting [a-z][a-z0-9-]{0,31} [0-9]{1,7}ms$)");
    check(rows.size() == 8, "Still starting exceeded the per-run limit");
    for (const auto& row : rows) check(std::regex_match(row, pattern), "Still starting did not match the whitelist");
}

void runBrokenDiagnosticWriterTests() {
    nowMs = 0;
    int attempts = 0;
    auto broken = [&](const std::string&) { ++attempts; throw std::runtime_error("write failed"); };
    StartupDiagnostics startup(broken, fakeClock);
    RuntimeDiagnostics runtime(broken, nowMs, fakeClock);
    runtime.beginStarting();
    nowMs = 5000;
    startup.complete();
    startup.initialized(0);
    runtime.requestTimedOut("status");
    runtime.observeStarting(StartingReason::playbackReportPending);
    check(attempts == 4, "A logging failure skipped a diagnostic write path");
}
}

void runStartupDiagnosticsTests() {
    std::vector<std::string> rows;
    StartupDiagnostics diagnostics([&](const std::string& line) { rows.push_back(line); });
    bool rethrown = false;
    try {
        diagnostics.run([&] {
            diagnostics.step(StartupStep::guardianLaunch);
            throw StartupNativeError("private source path and device identity", 5);
        });
    } catch (const StartupNativeError& error) { rethrown = error.nativeCode() == 5; }
    check(rethrown, "Startup diagnostics changed the original exception");
    check(rows.size() == 1, "Startup failure record missing");
    check(rows.front() == "Startup failure guardian GUARD_LAUNCH_FAILED 0x00000005", "Startup failure leaked text or lost native code");
    check(startupFailureLine(StartupStep::notificationsCreate, 0x8889000aU) ==
        "Startup failure notifications NOTIFICATION_CREATE_FAILED 0x8889000A", "HRESULT formatting changed");
    check(startupFailureLine(static_cast<StartupStep>(999), 5).empty(), "Unknown startup step was emitted");
    rows.clear();
    try {
        diagnostics.run([&] { diagnostics.step(StartupStep::pipe); throw std::system_error(32, std::system_category(), "private path"); });
    } catch (const std::system_error&) {}
    check(rows.size() == 1 && rows.front() == "Startup failure pipe PIPE_SETUP_FAILED 0x00000020", "System error code was lost");
    rows.clear();
    try {
        diagnostics.run([&] { diagnostics.step(StartupStep::outputSelection); throw std::runtime_error("device identity"); });
    } catch (const std::runtime_error&) {}
    check(rows.size() == 1 && rows.front() == "Startup failure output OUTPUT_SELECTION_FAILED 0x00000000", "Unknown exception text was emitted");
    StartupDiagnostics brokenWriter([](const std::string&) { throw std::runtime_error("write failed"); });
    rethrown = false;
    try { brokenWriter.run([] { throw StartupNativeError("original", 5); }); }
    catch (const StartupNativeError&) { rethrown = true; }
    check(rethrown, "Diagnostic write failure replaced the startup exception");
    rows.clear();
    check(diagnostics.run([] { return 7; }) == 7 && rows.empty(), "Successful startup emitted a failure");
    {
        StartupEnumerationScope scope(diagnostics);
        hikariOnEnumerationFailure(7, E_FAIL);
        hikariBeginEnumeration();
        try { diagnostics.run([&] { diagnostics.step(StartupStep::outputSelection); throw std::runtime_error("output"); }); }
        catch (const std::runtime_error&) {}
        check(rows.size() == 1 && rows.front() == "Startup failure output OUTPUT_SELECTION_FAILED 0x00000000", "Retried enumeration kept a stale failure");
        rows.clear();
        hikariOnEnumerationFailure(999, E_FAIL);
        try { diagnostics.run([&] { diagnostics.step(StartupStep::audioInitialize); throw std::runtime_error("audio"); }); }
        catch (const std::runtime_error&) {}
        check(rows.size() == 1 && rows.front() == "Startup failure audio AUDIO_INITIALIZE_FAILED 0x00000000", "Unknown enumeration hook was accepted");
        rows.clear();
    }
    hikariOnEnumerationFailure(7, E_FAIL);
    try { diagnostics.run([] { throw std::runtime_error("audio"); }); }
    catch (const std::runtime_error&) {}
    check(rows.size() == 1 && rows.front() == "Startup failure audio AUDIO_INITIALIZE_FAILED 0x00000000", "Enumeration scope remained active after destruction");
    rows.clear();
    diagnostics.complete();
    try { diagnostics.run([] { throw std::runtime_error("runtime failure"); }); }
    catch (const std::runtime_error&) {}
    check(rows.empty(), "Runtime failure was classified as startup failure");
    runSlowStartupTests();
    runRequestTimeoutTests();
    runStillStartingTests();
    runBrokenDiagnosticWriterTests();
}
}
