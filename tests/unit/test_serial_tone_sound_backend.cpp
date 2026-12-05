// SPDX-License-Identifier: GPL-3.0-or-later

#include "serial_tone_sound_backend.h"

#include <filesystem>
#include <fstream>
#include <unistd.h>

#include "../catch_amalgamated.hpp"

namespace fs = std::filesystem;

namespace {
struct TempDir {
    fs::path path;
    TempDir() {
        char tmpl[] = "/tmp/helix_serial_tone_XXXXXX";
        path = mkdtemp(tmpl);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    void link(const std::string& name) const {
        fs::create_symlink("/dev/null", path / name);
    }
};
} // namespace

TEST_CASE("Serial tone: the env override names the port", "[lcars][sound]") {
    TempDir dir;
    dir.link("usb-Raspberry_Pi_Q2C-LCARS_Sound_E66138-if00");
    REQUIRE(SerialToneSoundBackend::find_device("/dev/ttyACM7", dir.path.string()) ==
            "/dev/ttyACM7");
}

TEST_CASE("Serial tone: finds the Pico by its USB product name", "[lcars][sound]") {
    TempDir dir;
    dir.link("usb-1a86_USB_Serial-if00-port0");
    dir.link("usb-Raspberry_Pi_Q2C-LCARS_Sound_E66138-if00");
    REQUIRE(SerialToneSoundBackend::find_device(nullptr, dir.path.string()) ==
            (dir.path / "usb-Raspberry_Pi_Q2C-LCARS_Sound_E66138-if00").string());
    REQUIRE(SerialToneSoundBackend::find_device("", dir.path.string()) ==
            (dir.path / "usb-Raspberry_Pi_Q2C-LCARS_Sound_E66138-if00").string());
}

TEST_CASE("Serial tone: no Pico means no port", "[lcars][sound]") {
    TempDir dir;
    dir.link("usb-1a86_USB_Serial-if00-port0");
    REQUIRE(SerialToneSoundBackend::find_device(nullptr, dir.path.string()).empty());
    REQUIRE(SerialToneSoundBackend::find_device(nullptr, "/nonexistent/by-id").empty());
}

TEST_CASE("Serial tone: a port that cannot open is refused", "[lcars][sound]") {
    SerialToneSoundBackend backend;
    REQUIRE_FALSE(backend.initialize("/nonexistent/ttyACM0"));
}

TEST_CASE("Serial tone: a port whose writes fail (Pico pulled) stays quiet", "[lcars][sound]") {
    // /dev/full fails every write with ENOSPC, the way a pulled USB device fails
    // with EIO: the backend closes the port and later tones are no-ops.
    SerialToneSoundBackend backend;
    backend.initialize("/dev/full");
    for (int i = 0; i < 50; ++i) {
        backend.set_tone(440.0f + i, 1.0f, 0.5f);
        backend.silence();
    }
    SUCCEED("no crash after repeated writes to a failing port");
}
