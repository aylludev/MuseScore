/*
 * SPDX-License-Identifier: GPL-3.0-only
 * ScoreApp spike: silent audio driver so the app can start on Android
 * before a real Oboe/AAudio driver exists. Never produces sound.
 */
#pragma once

#include "audio/iaudiodriver.h"

namespace muse::audio {
class NullAudioDriver : public IAudioDriver
{
public:
    void init() override {}
    std::string name() const override { return "Null"; }
    AudioDeviceID defaultDevice() const override { return "null"; }

    bool open(const Spec& spec, Spec* activeSpec) override
    {
        m_spec = spec;
        m_spec.deviceId = "null";
        if (activeSpec) {
            *activeSpec = m_spec;
        }
        m_opened = true;
        return true;
    }

    void close() override { m_opened = false; }
    bool isOpened() const override { return m_opened; }
    const Spec& activeSpec() const override { return m_spec; }
    async::Channel<Spec> activeSpecChanged() const override { return m_specChanged; }
    std::vector<samples_t> availableOutputDeviceBufferSizes() const override { return { 1024 }; }
    std::vector<sample_rate_t> availableOutputDeviceSampleRates() const override { return { 48000 }; }
    AudioDeviceList availableOutputDevices() const override { return { { "null", "No audio output" } }; }
    async::Notification availableOutputDevicesChanged() const override { return m_devicesChanged; }

private:
    Spec m_spec;
    bool m_opened = false;
    async::Channel<Spec> m_specChanged;
    async::Notification m_devicesChanged;
};
}
