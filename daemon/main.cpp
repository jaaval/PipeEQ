#include <atomic>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>

#include <pipewire/pipewire.h>

#include "audio_engine.h"
#include "dbus_service.h"
#include "version.h"

namespace {

std::atomic<bool> g_running{true};
std::mutex g_wakeMutex;
std::condition_variable g_wake;

void onSignal(int /*signum*/) {
    g_running.store(false);
    g_wake.notify_all();
}

void printUsage(const char* argv0) {
    std::printf("Usage: %s [OPTION]\n", argv0);
    std::printf("\n");
    std::printf("PipeEQ audio router and per-channel equalizer daemon\n");
    std::printf("\n");
    std::printf("Options:\n");
    std::printf("  -h, --help       Show this help message\n");
    std::printf("  -v, --version    Show version information\n");
    std::printf("\n");
    std::printf("Environment:\n");
    std::printf("  PIPEWIRE_DEBUG   Enable PipeWire debug output\n");
    std::printf("\n");
}

} // namespace

int main(int argc, char** argv) {
    // Handle command-line arguments before pw_init (which may consume them)
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        }
        if (arg == "-v" || arg == "--version") {
            std::printf("%s\n", pipeeq::getVersionString().c_str());
            return 0;
        }
    }

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    pw_init(&argc, &argv);

    pipeeq::AudioEngine engine;
    if (!engine.start()) {
        pw_deinit();
        return 1;
    }

    pipeeq::DbusService dbusService(engine);
    if (!dbusService.start()) {
        engine.stop();
        pw_deinit();
        return 1;
    }

    // Everything periodic - device reconciliation, the debounced config save,
    // signal emission - runs on DbusService's own service thread, which is also
    // the thread that dispatches incoming D-Bus calls. Unifying those is what
    // makes it possible to emit a signal from the reconciler at all; this used
    // to be a 200 ms sleep loop here that deliberately emitted nothing.
    {
        std::unique_lock<std::mutex> lock(g_wakeMutex);
        // Predicated wait rather than a bare one: a signal delivered between
        // the check and the wait would otherwise be missed until the timeout.
        g_wake.wait_for(lock, std::chrono::hours(24 * 365),
                         [] { return !g_running.load(); });
        while (g_running.load()) {
            g_wake.wait_for(lock, std::chrono::seconds(1), [] { return !g_running.load(); });
        }
    }

    std::printf("pipeeq-daemon: shutting down\n");
    dbusService.stop();
    engine.stop();
    pw_deinit();
    return 0;
}
