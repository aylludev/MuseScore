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

#include "global/io/path.h"

namespace muse::audio {
//! FluidSynth reads soundfonts through native file APIs, which cannot open
//! Qt's assets:/ scheme. This copies the bundled soundfonts to app storage.
class AndroidSoundFontInstaller
{
public:
    //! Copies every file in assetsDir (non-recursive) to targetDir, skipping
    //! files that already exist with the same size. Returns targetDir, or an
    //! empty path if any copy failed.
    static io::path_t installBundledSoundFonts(const io::path_t& assetsDir, const io::path_t& targetDir);
};
}
