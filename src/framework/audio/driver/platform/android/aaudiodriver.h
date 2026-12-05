/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <aaudio/AAudio.h>

#include <QMetaObject>

#include "audio/iaudiodriver.h"

namespace muse::audio {
// Output driver based on the Android NDK AAudio API.
//
// Threading model:
// - open(), close(), the destructor and the application state handler run on the caller's thread
//   and take m_streamMutex around every operation on the stream.
// - The data callback runs on the AAudio real-time thread: it only calls the engine callback.
// - The error callback never touches the stream: on a disconnect it only flags a reopen request
//   (under m_reopenMutex, which is never held while calling AAudio) and wakes the reopen worker.
// - The reopen worker is owned by the driver and joined in the destructor. It reopens the stream
//   under m_streamMutex, and only if the driver is still opened.
class AAudioDriver : public IAudioDriver
{
public:
    AAudioDriver();
    ~AAudioDriver() override;

    void init() override;

    std::string name() const override;

    AudioDeviceID defaultDevice() const override;

    bool open(const Spec& spec, Spec* activeSpec) override;
    void close() override;
    bool isOpened() const override;

    const Spec& activeSpec() const override;
    async::Channel<Spec> activeSpecChanged() const override;

    std::vector<samples_t> availableOutputDeviceBufferSizes() const override;
    std::vector<sample_rate_t> availableOutputDeviceSampleRates() const override;
    AudioDeviceList availableOutputDevices() const override;
    async::Notification availableOutputDevicesChanged() const override;

private:
    static aaudio_data_callback_result_t onAAudioData(AAudioStream* stream, void* userData, void* audioData, int32_t numFrames);
    static void onAAudioError(AAudioStream* stream, void* userData, aaudio_result_t error);

    bool openStreamLocked(const Spec& spec);
    void closeStreamLocked();
    void startReopenWorkerIfNeeded();
    void reopenWorkerLoop();
    void onApplicationStateChanged(Qt::ApplicationState state);

    std::mutex m_streamMutex;
    AAudioStream* m_stream = nullptr;
    std::atomic<AAudioStream*> m_callbackStream = nullptr; // read by the error callback, lock-free
    std::atomic<bool> m_opened = false;
    bool m_suspended = false;

    Spec m_requestedSpec;
    Spec m_activeSpec;
    Callback m_callback;          // used by the data callback, set before the stream starts
    int32_t m_channelCount = 0;   // used by the data callback, set before the stream starts

    std::mutex m_reopenMutex;
    std::condition_variable m_reopenCondition;
    bool m_reopenRequested = false;
    bool m_reopenWorkerExit = false;
    std::thread m_reopenWorker;

    QMetaObject::Connection m_appStateConnection;

    async::Channel<Spec> m_activeSpecChanged;
    async::Notification m_availableOutputDevicesChanged;
};
}
