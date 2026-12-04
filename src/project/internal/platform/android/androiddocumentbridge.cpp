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
#include <QSaveFile>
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

static QJniObject bridgeContext()
{
    return QNativeInterface::QAndroidApplication::context();
}

//! Writes through ScoreAppDocuments.write: ContentResolver "wt" (truncates, so a shorter save
//! leaves no stale tail) and a real close, which cloud providers need to upload the file.
static Ret bridgeWriteDocument(const QString& uri, const QByteArray& data)
{
    QJniEnvironment env;
    jbyteArray bytes = env->NewByteArray(data.size());
    if (!bytes) {
        env.checkAndClearExceptions();
        return make_ret(Ret::Code::UnknownError, std::string("not enough memory to save"));
    }
    env->SetByteArrayRegion(bytes, 0, data.size(), reinterpret_cast<const jbyte*>(data.constData()));
    const bool ok = QJniObject::callStaticMethod<jboolean>(
        "org/scoreapp/app/ScoreAppDocuments", "write", "(Landroid/content/Context;Ljava/lang/String;[B)Z",
        bridgeContext().object(), QJniObject::fromString(uri).object<jstring>(), bytes);
    env->DeleteLocalRef(bytes);
    if (env.checkAndClearExceptions() || !ok) {
        LOGE() << "cannot write document " << uri;
        return make_ret(Ret::Code::UnknownError, std::string("cannot write the document"));
    }
    return make_ok();
}

static void bridgePersistPermission(const QString& uri)
{
    QJniEnvironment env;
    QJniObject::callStaticMethod<void>("org/scoreapp/app/ScoreAppDocuments", "persist",
                                       "(Landroid/content/Context;Ljava/lang/String;)V",
                                       bridgeContext().object(), QJniObject::fromString(uri).object<jstring>());
    env.checkAndClearExceptions();
}

//! Streams a document into a local file in chunks, so a large file never sits in memory whole.
static Ret bridgeImportFile(const QString& from, const QString& to)
{
    QFile in(from);
    if (!in.open(QIODevice::ReadOnly)) {
        LOGE() << "cannot read " << from << ": " << in.errorString();
        return make_ret(Ret::Code::UnknownError, in.errorString().toStdString());
    }
    QSaveFile out(to);
    if (!out.open(QIODevice::WriteOnly)) {
        LOGE() << "cannot write " << to << ": " << out.errorString();
        return make_ret(Ret::Code::UnknownError, out.errorString().toStdString());
    }
    constexpr qint64 CHUNK = 1024 * 1024;
    while (!in.atEnd()) {
        const QByteArray chunk = in.read(CHUNK);
        if (chunk.isEmpty() && in.error() != QFileDevice::NoError) {
            LOGE() << "read error on " << from << ": " << in.errorString();
            out.cancelWriting();
            return make_ret(Ret::Code::UnknownError, in.errorString().toStdString());
        }
        if (out.write(chunk) != chunk.size()) {
            LOGE() << "short write to " << to << ": " << out.errorString();
            out.cancelWriting();
            return make_ret(Ret::Code::UnknownError, std::string("short write"));
        }
    }
    if (!out.commit()) {
        LOGE() << "cannot commit " << to << ": " << out.errorString();
        return make_ret(Ret::Code::UnknownError, out.errorString().toStdString());
    }
    return make_ok();
}

static Ret bridgeExportFile(const QString& from, const QString& uri)
{
    QFile in(from);
    if (!in.open(QIODevice::ReadOnly)) {
        LOGE() << "cannot read " << from << ": " << in.errorString();
        return make_ret(Ret::Code::UnknownError, in.errorString().toStdString());
    }
    const QByteArray data = in.readAll();
    if (data.size() != in.size()) {
        LOGE() << "short read of " << from;
        return make_ret(Ret::Code::UnknownError, std::string("short read"));
    }
    return bridgeWriteDocument(uri, data);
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

QString AndroidDocumentBridge::documentFileName(const io::path_t& uri)
{
    QString name = QFileInfo(uri.toQString()).fileName(); // the document's display name for content URIs
    if (name.isEmpty() || name.contains('/') || name.contains(':')) {
        name = QStringLiteral("score");
    }
    if (QFileInfo(name).suffix().isEmpty()) {
        name += QStringLiteral(".mscz");
    }
    return name;
}

io::path_t AndroidDocumentBridge::workingPathFor(const io::path_t& uri) const
{
    const QString uriStr = uri.toQString();
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(uriStr.toUtf8(), QCryptographicHash::Sha1).toHex());
    return io::path_t(bridgeDocumentsRoot() + "/" + hash + "/" + documentFileName(uri));
}

bool AndroidDocumentBridge::isWorkingPath(const io::path_t& path)
{
    return path.toQString().startsWith(bridgeDocumentsRoot() + "/");
}

RetVal<io::path_t> AndroidDocumentBridge::importDocument(const io::path_t& uri)
{
    const io::path_t working = workingPathFor(uri);
    QDir().mkpath(QFileInfo(working.toQString()).absolutePath());

    Ret ret = bridgeImportFile(uri.toQString(), working.toQString());
    if (!ret) {
        return ret;
    }

    bridgePersistPermission(uri.toQString());
    m_uriByWorkingPath[working.toStdString()] = uri.toStdString();
    if (!store()) {
        return make_ret(Ret::Code::UnknownError, std::string("cannot record the document"));
    }
    return RetVal<io::path_t>::make_ok(working);
}

RetVal<io::path_t> AndroidDocumentBridge::workingPathForNewDocument(const io::path_t& uri)
{
    const io::path_t working = workingPathFor(uri);
    QDir().mkpath(QFileInfo(working.toQString()).absolutePath());

    bridgePersistPermission(uri.toQString());
    m_uriByWorkingPath[working.toStdString()] = uri.toStdString();
    if (!store()) {
        return make_ret(Ret::Code::UnknownError, std::string("cannot record the document"));
    }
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
        if (isWorkingPath(workingPath)) {
            // A working copy whose document is unknown: saving it alone would leave the document stale.
            LOGE() << "no document recorded for " << workingPath;
            return make_ret(Ret::Code::UnknownError, std::string("the original document is unknown"));
        }
        return make_ok(); // an ordinary local file: nothing to export
    }
    return bridgeExportFile(workingPath.toQString(), uri->toQString());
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

bool AndroidDocumentBridge::store() const
{
    QJsonObject obj;
    for (const auto& [working, uri] : m_uriByWorkingPath) {
        obj.insert(QString::fromStdString(working), QString::fromStdString(uri));
    }
    QDir().mkpath(bridgeDocumentsRoot());
    // Atomic: a full disk or a crash mid-write keeps the previous index instead of an empty one.
    QSaveFile f(bridgeIndexPath());
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(obj).toJson()) < 0 || !f.commit()) {
        LOGE() << "cannot write document index: " << f.errorString();
        return false;
    }
    return true;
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
    QJniObject activity = bridgeContext();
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
