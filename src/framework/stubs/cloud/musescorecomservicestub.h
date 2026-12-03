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
#pragma once

#include "cloud/musescorecom/imusescorecomservice.h"

namespace muse::cloud {
//! Used when the cloud module is disabled: every call fails with Ret::Code::NotSupported,
//! so callers report "not available" instead of acting on empty data.
class MuseScoreComServiceStub : public IMuseScoreComService
{
public:
    MuseScoreComServiceStub(IAuthorizationServicePtr authorization, IMuseScoreComConvertServicePtr convert);

    IAuthorizationServicePtr authorization() override;
    IMuseScoreComConvertServicePtr convert() override;
    QUrl scoreManagerUrl() const override;

    ProgressPtr uploadScore(DevicePtr scoreData, const QString& title, cloud::Visibility visibility = cloud::Visibility::Private,
                            const QUrl& sourceUrl = QUrl(), int revisionId = 0) override;
    ProgressPtr uploadAudio(DevicePtr audioData, const QString& audioFormat, const QUrl& sourceUrl) override;

    RetVal<ScoreInfo> downloadScoreInfo(const QUrl& sourceUrl) override;
    RetVal<ScoreInfo> downloadScoreInfo(int scoreId) override;
    async::Promise<ScoresList> downloadScoresList(int scoresPerBatch, int batchNumber) override;
    ProgressPtr downloadScore(int scoreId, DevicePtr scoreData, const QString& hash = QString(),
                              const QString& secret = QString()) override;
    async::Promise<Ret> deleteScore(int scoreId) override;

private:
    IAuthorizationServicePtr m_authorization;
    IMuseScoreComConvertServicePtr m_convert;
};

//! A progress that finishes with NotSupported on the next event-loop turn,
//! after the caller has subscribed to finished().
ProgressPtr makeNotSupportedProgress();
}
