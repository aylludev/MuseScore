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
#include "musescorecomconvertservicestub.h"

#include "musescorecomservicestub.h"

using namespace muse;
using namespace muse::cloud;

template<typename T>
static async::Promise<RetVal<T> > notSupported()
{
    return async::make_promise<RetVal<T> >([](auto resolve) {
        return resolve(RetVal<T>(make_ret(Ret::Code::NotSupported)));
    });
}

async::Promise<RetVal<ConvertConfig> > MuseScoreComConvertServiceStub::fetchConfig()
{
    return notSupported<ConvertConfig>();
}

ProgressPtr MuseScoreComConvertServiceStub::uploadToConvert(const ConvertUploadDataPtr&)
{
    return makeNotSupportedProgress();
}

async::Promise<RetVal<ConvertQueueList> > MuseScoreComConvertServiceStub::fetchQueue()
{
    return notSupported<ConvertQueueList>();
}

async::Promise<RetVal<ConvertResult> > MuseScoreComConvertServiceStub::submitReview(ConvertType, int, ReviewRating, const QString&)
{
    return notSupported<ConvertResult>();
}

async::Promise<Ret> MuseScoreComConvertServiceStub::submitReviewComment(ConvertType, int, const QString&)
{
    return async::make_promise<Ret>([](auto resolve) {
        return resolve(make_ret(Ret::Code::NotSupported));
    });
}

async::Promise<Ret> MuseScoreComConvertServiceStub::deleteConversion(ConvertType, int)
{
    return async::make_promise<Ret>([](auto resolve) {
        return resolve(make_ret(Ret::Code::NotSupported));
    });
}
