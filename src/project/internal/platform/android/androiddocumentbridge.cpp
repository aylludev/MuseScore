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
#include "androiddocumentbridge.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJniEnvironment>
#include <QJniObject>
#include <QCoreApplication>
#include <QMetaObject>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>

#include "log.h"

using namespace muse;
using namespace mu::project;

static QString bridgeDocumentsRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/documents";
}

static QString bridgeIndexPath()
{
    return bridgeDocumentsRoot() + "/index.json";
}

//! Opens a document through ContentResolver. Qt's content:// file engine doesn't ask for
//! "wt", and some providers then don't truncate: a shorter save leaves stale bytes at the end.
static int bridgeOpenDocumentFd(const QString& uri, const char* mode)
{
    QJniEnvironment env;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    QJniObject resolver = context.callObjectMethod("getContentResolver", "()Landroid/content/ContentResolver;");
    QJniObject jUri = QJniObject::callStaticObjectMethod("android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
                                                         QJniObject::fromString(uri).object<jstring>());
    QJniObject pfd = resolver.callObjectMethod("openFileDescriptor",
                                               "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;",
                                               jUri.object(), QJniObject::fromString(QString::fromLatin1(mode)).object<jstring>());
    if (env.checkAndClearExceptions() || !pfd.isValid()) {
        LOGE() << "cannot open document " << uri << " with mode " << mode;
        return -1;
    }
    return pfd.callMethod<jint>("detachFd");
}

static Ret bridgeWriteDocument(const QString& uri, const QByteArray& data)
{
    const int fd = bridgeOpenDocumentFd(uri, "wt");
    if (fd < 0) {
        return make_ret(Ret::Code::UnknownError, std::string("cannot open document for writing"));
    }
    QFile out;
    if (!out.open(fd, QIODevice::WriteOnly, QFileDevice::AutoCloseHandle)) {
        LOGE() << "cannot write document " << uri << ": " << out.errorString();
        return make_ret(Ret::Code::UnknownError, out.errorString().toStdString());
    }
    const qint64 written = out.write(data);
    const bool flushed = out.flush();
    out.close();
    if (written != data.size() || !flushed) {
        LOGE() << "short write to " << uri << ": " << written << " of " << data.size() << " bytes";
        return make_ret(Ret::Code::UnknownError, std::string("short write"));
    }
    return make_ok();
}

static Ret bridgeCopyFile(const QString& from, const QString& to)
{
    QFile in(from);
    if (!in.open(QIODevice::ReadOnly)) {
        LOGE() << "cannot read " << from << ": " << in.errorString();
        return make_ret(Ret::Code::UnknownError, in.errorString().toStdString());
    }
    const QByteArray data = in.readAll();

    if (to.startsWith(QLatin1String("content://"))) {
        return bridgeWriteDocument(to, data);
    }

    QFile out(to);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        LOGE() << "cannot write " << to << ": " << out.errorString();
        return make_ret(Ret::Code::UnknownError, out.errorString().toStdString());
    }
    const qint64 written = out.write(data);
    out.close();
    if (written != data.size()) {
        LOGE() << "short write to " << to << ": " << written << " of " << data.size() << " bytes";
        return make_ret(Ret::Code::UnknownError, std::string("short write"));
    }
    return make_ok();
}

AndroidDocumentBridge& AndroidDocumentBridge::instance()
{
    static AndroidDocumentBridge bridge;
    return bridge;
}

AndroidDocumentBridge::AndroidDocumentBridge()
{
    load();
}

bool AndroidDocumentBridge::isContentUri(const io::path_t& path)
{
    return path.toQString().startsWith(QLatin1String("content://"));
}

io::path_t AndroidDocumentBridge::workingPathFor(const io::path_t& uri) const
{
    const QString uriStr = uri.toQString();
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(uriStr.toUtf8(), QCryptographicHash::Sha1).toHex());

    QString name = QFileInfo(uriStr).fileName(); // the document's display name for content URIs
    if (name.isEmpty() || name.contains('/') || name.contains(':')) {
        name = QStringLiteral("score");
    }
    if (QFileInfo(name).suffix().isEmpty()) {
        name += QStringLiteral(".mscz");
    }
    return io::path_t(bridgeDocumentsRoot() + "/" + hash + "/" + name);
}

RetVal<io::path_t> AndroidDocumentBridge::importDocument(const io::path_t& uri)
{
    const io::path_t working = workingPathFor(uri);
    QDir().mkpath(QFileInfo(working.toQString()).absolutePath());

    Ret ret = bridgeCopyFile(uri.toQString(), working.toQString());
    if (!ret) {
        return ret;
    }

    m_uriByWorkingPath[working.toStdString()] = uri.toStdString();
    store();
    return RetVal<io::path_t>::make_ok(working);
}

RetVal<io::path_t> AndroidDocumentBridge::workingPathForNewDocument(const io::path_t& uri)
{
    const io::path_t working = workingPathFor(uri);
    QDir().mkpath(QFileInfo(working.toQString()).absolutePath());

    m_uriByWorkingPath[working.toStdString()] = uri.toStdString();
    store();
    return RetVal<io::path_t>::make_ok(working);
}

std::optional<io::path_t> AndroidDocumentBridge::documentUriFor(const io::path_t& workingPath) const
{
    auto it = m_uriByWorkingPath.find(workingPath.toStdString());
    if (it == m_uriByWorkingPath.end()) {
        return std::nullopt;
    }
    return io::path_t(it->second);
}

Ret AndroidDocumentBridge::exportDocument(const io::path_t& workingPath)
{
    std::optional<io::path_t> uri = documentUriFor(workingPath);
    if (!uri) {
        return make_ok(); // not a document-backed file: nothing to export
    }
    return bridgeCopyFile(workingPath.toQString(), uri->toQString());
}

void AndroidDocumentBridge::load()
{
    QFile f(bridgeIndexPath());
    if (!f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        m_uriByWorkingPath[it.key().toStdString()] = it.value().toString().toStdString();
    }
}

void AndroidDocumentBridge::store() const
{
    QJsonObject obj;
    for (const auto& [working, uri] : m_uriByWorkingPath) {
        obj.insert(QString::fromStdString(working), QString::fromStdString(uri));
    }
    QDir().mkpath(bridgeDocumentsRoot());
    QFile f(bridgeIndexPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        LOGE() << "cannot write document index: " << f.errorString();
        return;
    }
    f.write(QJsonDocument(obj).toJson());
}

static std::function<void(const QString&)> s_openDocumentHandler;

static void deliverOpenDocument(JNIEnv* env, jclass, jstring juri)
{
    const QString uri = QJniObject(juri).toString();
    Q_UNUSED(env);
    QMetaObject::invokeMethod(qApp, [uri]() {
        LOGI() << "open document from intent: " << uri;
        if (s_openDocumentHandler) {
            s_openDocumentHandler(uri);
        }
    }, Qt::QueuedConnection);
}

void AndroidDocumentBridge::setOpenDocumentHandler(std::function<void(const QString& uri)> handler)
{
    s_openDocumentHandler = std::move(handler);

    static const char* ACTIVITY_CLASS = "org/scoreapp/app/ScoreAppActivity";
    QJniEnvironment env;
    const JNINativeMethod methods[] = {
        { "openDocument", "(Ljava/lang/String;)V", reinterpret_cast<void*>(deliverOpenDocument) },
    };
    if (!env.registerNativeMethods(ACTIVITY_CLASS, methods, 1)) {
        LOGE() << "cannot register " << ACTIVITY_CLASS << ".openDocument";
        return;
    }
    // From now on the activity calls openDocument directly; this also delivers the cold-start intent.
    QJniObject::callStaticMethod<void>(ACTIVITY_CLASS, "nativeReady", "()V");
}

Ret AndroidDocumentBridge::shareFile(const io::path_t& path, const std::string& mime)
{
    QJniEnvironment env;
    QJniObject activity = QNativeInterface::QAndroidApplication::context();
    const bool ok = QJniObject::callStaticMethod<jboolean>(
        "org/scoreapp/app/ScoreAppShare", "share", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)Z",
        activity.object(), QJniObject::fromString(path.toQString()).object<jstring>(),
        QJniObject::fromString(QString::fromStdString(mime)).object<jstring>());
    if (env.checkAndClearExceptions() || !ok) {
        LOGE() << "cannot share " << path;
        return make_ret(Ret::Code::UnknownError, std::string("No app could receive the file."));
    }
    return make_ok();
}
