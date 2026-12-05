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
#include "aaudiodriver.h"

#include <QGuiApplication>

#include "log.h"
#include "runtime.h"

using namespace muse;
using namespace muse::audio;

static constexpr int32_t AAUDIO_DRIVER_CHANNEL_COUNT = 2;
static constexpr char AAUDIO_DRIVER_DEVICE_NAME[] = "Device speaker / output";

AAudioDriver::AAudioDriver()
{
}

AAudioDriver::~AAudioDriver()
{
    if (m_appStateConnection) {
        QObject::disconnect(m_appStateConnection);
    }

    // After close() returns the stream is closed, so AAudio delivers no more callbacks to `this`
    close();

    {
        std::lock_guard<std::mutex> lock(m_reopenMutex);
        m_reopenWorkerExit = true;
    }
    m_reopenCondition.notify_one();

    if (m_reopenWorker.joinable()) {
        m_reopenWorker.join();
    }
}

void AAudioDriver::init()
{
    auto app = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    if (!app || m_appStateConnection) {
        return;
    }

    m_appStateConnection = QObject::connect(app, &QGuiApplication::applicationStateChanged, [this](Qt::ApplicationState state) {
        onApplicationStateChanged(state);
    });
}

std::string AAudioDriver::name() const
{
    return "AAudio";
}

AudioDeviceID AAudioDriver::defaultDevice() const
{
    return DEFAULT_DEVICE_ID;
}

bool AAudioDriver::open(const Spec& spec, Spec* activeSpec)
{
    IF_ASSERT_FAILED(spec.callback) {
        return false;
    }

    startReopenWorkerIfNeeded();

    std::lock_guard<std::mutex> lock(m_streamMutex);

    m_opened = false;
    closeStreamLocked();

    m_requestedSpec = spec;
    if (!openStreamLocked(spec)) {
        return false;
    }

    m_opened = true;

    if (activeSpec) {
        *activeSpec = m_activeSpec;
    }

    m_activeSpecChanged.send(m_activeSpec);

    if (!m_suspended) {
        aaudio_result_t result = AAudioStream_requestStart(m_stream);
        if (result != AAUDIO_OK) {
            LOGE() << "Failed to start stream: " << AAudio_convertResultToText(result);
            closeStreamLocked();
            m_opened = false;
            return false;
        }
    }

    return true;
}

void AAudioDriver::close()
{
    std::lock_guard<std::mutex> lock(m_streamMutex);

    // Clearing m_opened under the stream mutex guarantees the reopen worker never reopens after close
    m_opened = false;
    closeStreamLocked();
}

bool AAudioDriver::isOpened() const
{
    return m_opened;
}

const IAudioDriver::Spec& AAudioDriver::activeSpec() const
{
    return m_activeSpec;
}

async::Channel<IAudioDriver::Spec> AAudioDriver::activeSpecChanged() const
{
    return m_activeSpecChanged;
}

std::vector<samples_t> AAudioDriver::availableOutputDeviceBufferSizes() const
{
    return { 256, 512, 1024, 2048 };
}

std::vector<sample_rate_t> AAudioDriver::availableOutputDeviceSampleRates() const
{
    return { 44100, 48000 };
}

AudioDeviceList AAudioDriver::availableOutputDevices() const
{
    return { { DEFAULT_DEVICE_ID, AAUDIO_DRIVER_DEVICE_NAME } };
}

async::Notification AAudioDriver::availableOutputDevicesChanged() const
{
    return m_availableOutputDevicesChanged;
}

aaudio_data_callback_result_t AAudioDriver::onAAudioData(AAudioStream*, void* userData, void* audioData, int32_t numFrames)
{
    // Real-time thread: no allocation, no locks, no logging
    AAudioDriver* self = static_cast<AAudioDriver*>(userData);
    const int len = static_cast<int>(numFrames * self->m_channelCount * sizeof(float));
    self->m_callback(reinterpret_cast<uint8_t*>(audioData), len);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void AAudioDriver::onAAudioError(AAudioStream* stream, void* userData, aaudio_result_t error)
{
    // Must not stop, close or reopen the stream here: hand the work over to the reopen worker
    if (error != AAUDIO_ERROR_DISCONNECTED) {
        return;
    }

    AAudioDriver* self = static_cast<AAudioDriver*>(userData);
    if (stream != self->m_callbackStream.load()) {
        return; // a stale stream that has already been replaced
    }

    {
        std::lock_guard<std::mutex> lock(self->m_reopenMutex);
        self->m_reopenRequested = true;
    }
    self->m_reopenCondition.notify_one();
}

bool AAudioDriver::openStreamLocked(const Spec& spec)
{
    AAudioStreamBuilder* builder = nullptr;
    aaudio_result_t result = AAudio_createStreamBuilder(&builder);
    if (result != AAUDIO_OK) {
        LOGE() << "Failed to create stream builder: " << AAudio_convertResultToText(result);
        return false;
    }

    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(builder, AAUDIO_DRIVER_CHANNEL_COUNT);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    if (spec.output.sampleRate > 0) {
        AAudioStreamBuilder_setSampleRate(builder, static_cast<int32_t>(spec.output.sampleRate));
    }
    if (spec.output.samplesPerChannel > 0) {
        AAudioStreamBuilder_setFramesPerDataCallback(builder, static_cast<int32_t>(spec.output.samplesPerChannel));
    }
    AAudioStreamBuilder_setDataCallback(builder, &AAudioDriver::onAAudioData, this);
    AAudioStreamBuilder_setErrorCallback(builder, &AAudioDriver::onAAudioError, this);

    AAudioStream* stream = nullptr;
    result = AAudioStreamBuilder_openStream(builder, &stream);
    AAudioStreamBuilder_delete(builder);

    if (result != AAUDIO_OK) {
        LOGE() << "Failed to open stream: " << AAudio_convertResultToText(result);
        return false;
    }

    const int32_t channelCount = AAudioStream_getChannelCount(stream);
    const aaudio_format_t format = AAudioStream_getFormat(stream);
    if (channelCount != AAUDIO_DRIVER_CHANNEL_COUNT || format != AAUDIO_FORMAT_PCM_FLOAT) {
        LOGE() << "Unsupported stream configuration, channels: " << channelCount << ", format: " << format;
        AAudioStream_close(stream);
        return false;
    }

    const int32_t framesPerCallback = AAudioStream_getFramesPerDataCallback(stream);

    // The stream is not started yet, so the data callback cannot run while these are written
    m_callback = spec.callback;
    m_channelCount = channelCount;

    m_activeSpec = spec;
    m_activeSpec.deviceId = DEFAULT_DEVICE_ID;
    m_activeSpec.output.sampleRate = static_cast<sample_rate_t>(AAudioStream_getSampleRate(stream));
    m_activeSpec.output.samplesPerChannel = framesPerCallback > 0
                                            ? static_cast<samples_t>(framesPerCallback)
                                            : spec.output.samplesPerChannel;
    m_activeSpec.output.audioChannelCount = static_cast<audioch_t>(channelCount);

    m_stream = stream;
    m_callbackStream = stream;

    LOGI() << "Opened stream, sampleRate: " << m_activeSpec.output.sampleRate
           << ", framesPerCallback: " << m_activeSpec.output.samplesPerChannel
           << ", framesPerBurst: " << AAudioStream_getFramesPerBurst(stream)
           << ", bufferSize: " << AAudioStream_getBufferSizeInFrames(stream)
           << ", channels: " << channelCount;

    return true;
}

void AAudioDriver::closeStreamLocked()
{
    if (!m_stream) {
        return;
    }

    AAudioStream_requestStop(m_stream);
    LOGI() << "Closing stream, xruns: " << AAudioStream_getXRunCount(m_stream);

    m_callbackStream = nullptr;
    AAudioStream_close(m_stream);
    m_stream = nullptr;
}

void AAudioDriver::startReopenWorkerIfNeeded()
{
    if (m_reopenWorker.joinable()) {
        return;
    }

    m_reopenWorker = std::thread([this]() {
        reopenWorkerLoop();
    });
}

void AAudioDriver::reopenWorkerLoop()
{
    muse::runtime::setThreadName("aaudio_reopen");

    while (true) {
        {
            std::unique_lock<std::mutex> lock(m_reopenMutex);
            m_reopenCondition.wait(lock, [this]() { return m_reopenRequested || m_reopenWorkerExit; });
            if (m_reopenWorkerExit) {
                return;
            }
            m_reopenRequested = false;
        }

        std::lock_guard<std::mutex> lock(m_streamMutex);
        if (!m_opened) {
            continue; // closed in the meantime: never reopen after close
        }

        LOGI() << "Stream disconnected, reopening";

        // Keep the rate the engine is running at, so the active spec stays valid
        Spec reopenSpec = m_requestedSpec;
        reopenSpec.output.sampleRate = m_activeSpec.output.sampleRate;
        const OutputSpec previousOutput = m_activeSpec.output;

        closeStreamLocked();

        if (!openStreamLocked(reopenSpec)) {
            LOGE() << "Failed to reopen stream after disconnect";
            m_opened = false;
            continue;
        }

        if (m_activeSpec.output != previousOutput) {
            LOGW() << "Reopened stream output differs from the previous one: " << m_activeSpec.output
                   << ", previous: " << previousOutput;
        }

        if (!m_suspended) {
            aaudio_result_t result = AAudioStream_requestStart(m_stream);
            if (result != AAUDIO_OK) {
                LOGE() << "Failed to start reopened stream: " << AAudio_convertResultToText(result);
                continue;
            }
        }

        LOGI() << "Reopened stream after disconnect";
    }
}

void AAudioDriver::onApplicationStateChanged(Qt::ApplicationState state)
{
    std::lock_guard<std::mutex> lock(m_streamMutex);

    if (state == Qt::ApplicationSuspended) {
        LOGI() << "Application suspended, stopping stream";
        m_suspended = true;
        if (m_stream) {
            AAudioStream_requestStop(m_stream);
        }
    } else if (state == Qt::ApplicationActive) {
        LOGI() << "Application active, opened: " << (m_opened ? "true" : "false");
        m_suspended = false;
        if (m_opened && m_stream) {
            AAudioStream_requestStart(m_stream);
        }
    }
}
