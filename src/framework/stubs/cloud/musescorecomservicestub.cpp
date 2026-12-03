/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Copyright (C) 2026 ScoreApp contributors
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
#include "musescorecomservicestub.h"

#include "async/async.h"
#include "log.h"

using namespace muse;
using namespace muse::cloud;

ProgressPtr muse::cloud::makeNotSupportedProgress()
{
    ProgressPtr progress = std::make_shared<Progress>();
    async::Async::call(nullptr, [progress]() {
        progress->finish(make_ret(Ret::Code::NotSupported));
    });
    return progress;
}

MuseScoreComServiceStub::MuseScoreComServiceStub(IAuthorizationServicePtr authorization, IMuseScoreComConvertServicePtr convert)
    : m_authorization(std::move(authorization)), m_convert(std::move(convert))
{
}

IAuthorizationServicePtr MuseScoreComServiceStub::authorization()
{
    return m_authorization;
}

IMuseScoreComConvertServicePtr MuseScoreComServiceStub::convert()
{
    return m_convert;
}

QUrl MuseScoreComServiceStub::scoreManagerUrl() const
{
    return QUrl();
}

ProgressPtr MuseScoreComServiceStub::uploadScore(DevicePtr, const QString&, cloud::Visibility, const QUrl&, int)
{
    LOGW() << "cloud not available";
    return makeNotSupportedProgress();
}

ProgressPtr MuseScoreComServiceStub::uploadAudio(DevicePtr, const QString&, const QUrl&)
{
    LOGW() << "cloud not available";
    return makeNotSupportedProgress();
}

RetVal<ScoreInfo> MuseScoreComServiceStub::downloadScoreInfo(const QUrl&)
{
    return make_ret(Ret::Code::NotSupported);
}

RetVal<ScoreInfo> MuseScoreComServiceStub::downloadScoreInfo(int)
{
    return make_ret(Ret::Code::NotSupported);
}

async::Promise<ScoresList> MuseScoreComServiceStub::downloadScoresList(int, int)
{
    return async::make_promise<ScoresList>([](auto, auto reject) {
        Ret ret = make_ret(Ret::Code::NotSupported);
        return reject(ret.code(), ret.text());
    });
}

ProgressPtr MuseScoreComServiceStub::downloadScore(int, DevicePtr, const QString&, const QString&)
{
    LOGW() << "cloud not available";
    return makeNotSupportedProgress();
}

async::Promise<Ret> MuseScoreComServiceStub::deleteScore(int)
{
    return async::make_promise<Ret>([](auto resolve) {
        return resolve(make_ret(Ret::Code::NotSupported));
    });
}
