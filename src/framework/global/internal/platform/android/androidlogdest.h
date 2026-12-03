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

#include "logger.h"

namespace muse::logger {
//! Writes log messages to logcat (tag "mscore"), with the Android priority matching the message type.
class AndroidLogDest : public kors::logger::LogDest
{
public:
    explicit AndroidLogDest(const kors::logger::LogLayout& l);

    std::string name() const override;
    void write(const kors::logger::LogMsg& logMsg) override;
};
}
