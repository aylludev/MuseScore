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

#include "cloud/musescorecom/imusescorecomconvertservice.h"

namespace muse::cloud {
//! Used when the cloud module is disabled: every call fails with Ret::Code::NotSupported.
class MuseScoreComConvertServiceStub : public IMuseScoreComConvertService
{
public:
    async::Promise<RetVal<ConvertConfig> > fetchConfig() override;
    ProgressPtr uploadToConvert(const ConvertUploadDataPtr& data) override;
    async::Promise<RetVal<ConvertQueueList> > fetchQueue() override;
    async::Promise<RetVal<ConvertResult> > submitReview(ConvertType type, int id, ReviewRating review,
                                                        const QString& comment = QString()) override;
    async::Promise<Ret> submitReviewComment(ConvertType type, int id, const QString& comment) override;
    async::Promise<Ret> deleteConversion(ConvertType type, int id) override;
};
}
