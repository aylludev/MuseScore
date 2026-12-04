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

#include <functional>
#include <map>
#include <optional>
#include <string>

#include <QString>

#include "global/io/path.h"
#include "global/types/retval.h"

namespace mu::project {
//! Android documents come as Storage Access Framework content:// URIs, which can't be
//! renamed into or written next to, as MuseScore's save does. So MuseScore works on a
//! local working copy, and this bridge copies bytes between the copy and the document.
//! The working-copy -> URI mapping is persisted, so a recent file still saves back.
class AndroidDocumentBridge
{
public:
    static AndroidDocumentBridge& instance();

    static bool isContentUri(const muse::io::path_t& path);

    //! Copies the document to its working copy (replacing it) and returns the working path.
    muse::RetVal<muse::io::path_t> importDocument(const muse::io::path_t& uri);

    //! Working path for a document that is about to be written for the first time (Save As).
    muse::RetVal<muse::io::path_t> workingPathForNewDocument(const muse::io::path_t& uri);

    //! The file name a document's working copy gets (its display name), without copying anything.
    static QString documentFileName(const muse::io::path_t& uri);
    static bool isWorkingPath(const muse::io::path_t& path);

    std::optional<muse::io::path_t> documentUriFor(const muse::io::path_t& workingPath) const;

    //! Writes the working copy's bytes to its document and checks the full size was written.
    muse::Ret exportDocument(const muse::io::path_t& workingPath);

    //! Delivers documents that other apps open with ScoreApp (VIEW intents) to handler,
    //! on the main thread, including the one the app was cold-started with.
    //! Opens the Android share sheet for a file inside the app's files dir.
    static muse::Ret shareFile(const muse::io::path_t& path, const std::string& mime);

    static void setOpenDocumentHandler(std::function<void(const QString& uri)> handler);

private:
    AndroidDocumentBridge();

    muse::io::path_t workingPathFor(const muse::io::path_t& uri) const;
    void load();
    bool store() const;

    std::map<std::string, std::string> m_uriByWorkingPath;
};
}
