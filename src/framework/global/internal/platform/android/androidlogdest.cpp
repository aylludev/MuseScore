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
#include "androidlogdest.h"

#include <android/log.h>

using namespace kors::logger;
using muse::logger::AndroidLogDest;

static int androidPriority(const Type& type)
{
    if (type == Logger::ERRR) {
        return ANDROID_LOG_ERROR;
    }
    if (type == Logger::WARN) {
        return ANDROID_LOG_WARN;
    }
    if (type == Logger::DEBG) {
        return ANDROID_LOG_DEBUG;
    }
    return ANDROID_LOG_INFO;
}

AndroidLogDest::AndroidLogDest(const LogLayout& l)
    : LogDest(l)
{
}

std::string AndroidLogDest::name() const
{
    return "AndroidLogDest";
}

void AndroidLogDest::write(const LogMsg& logMsg)
{
    __android_log_write(androidPriority(logMsg.type), "mscore", m_layout.output(logMsg).c_str());
}
