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

#include "androidsoundfontinstaller.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "log.h"

using namespace muse;
using namespace muse::audio;

static bool copyFile(const QString& src, const QString& dst)
{
    const QString partPath = dst + QStringLiteral(".part");
    QFile::remove(partPath);

    if (!QFile::copy(src, partPath)) {
        LOGE() << "failed to copy " << src << " to " << partPath;
        return false;
    }

    if (QFile::exists(dst) && !QFile::remove(dst)) {
        LOGE() << "failed to remove old " << dst;
        QFile::remove(partPath);
        return false;
    }

    if (!QFile::rename(partPath, dst)) {
        LOGE() << "failed to rename " << partPath << " to " << dst;
        QFile::remove(partPath);
        return false;
    }

    return true;
}

io::path_t AndroidSoundFontInstaller::installBundledSoundFonts(const io::path_t& assetsDir, const io::path_t& targetDir)
{
    const QDir srcDir(assetsDir.toQString());
    if (!srcDir.exists()) {
        LOGE() << "assets dir not found: " << assetsDir;
        return io::path_t();
    }

    const QDir dstDir(targetDir.toQString());
    if (!dstDir.mkpath(QStringLiteral("."))) {
        LOGE() << "failed to create target dir: " << targetDir;
        return io::path_t();
    }

    bool ok = true;
    const QFileInfoList entries = srcDir.entryInfoList(QDir::Files);
    for (const QFileInfo& src : entries) {
        const QString dst = dstDir.filePath(src.fileName());
        const QFileInfo dstInfo(dst);

        if (dstInfo.exists() && dstInfo.size() == src.size()) {
            LOGI() << "soundfont up to date: " << dst << " (" << src.size() << " bytes)";
            continue;
        }

        if (!copyFile(src.filePath(), dst)) {
            ok = false;
            continue;
        }

        LOGI() << "soundfont copied: " << dst << " (" << src.size() << " bytes)";
    }

    return ok ? targetDir : io::path_t();
}
