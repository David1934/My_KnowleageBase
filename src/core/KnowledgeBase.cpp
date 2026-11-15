#include "core/KnowledgeBase.h"

#include "core/MarkdownUtils.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>

#include <string>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <shellapi.h>
#  if defined(Q_CC_MSVC)
#    pragma comment(lib, "shell32.lib")
#  endif
#endif

namespace {

QString normalizedPath(const QString &path)
{
    if (path.isEmpty()) return QString();
    return QDir::fromNativeSeparators(QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
}

Qt::CaseSensitivity pathCaseSensitivity()
{
#ifdef Q_OS_WIN
    return Qt::CaseInsensitive;
#else
    return Qt::CaseSensitive;
#endif
}

void setError(QString *target, const QString &message)
{
    if (target) *target = message;
}

// 将文件或目录移入系统回收站。
// Qt 5.15 起提供 QFile::moveToTrash，旧版本按平台分别兜底。
bool movePathToTrash(const QString &path, QString *errorMessage)
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    QString trashPath;
    if (QFile::moveToTrash(path, &trashPath)) return true;
    setError(errorMessage, KnowledgeBase::tr("无法移入回收站：%1").arg(path));
    return false;
#elif defined(Q_OS_WIN)
    // SHFileOperationW 要求路径以双 '\0' 结尾
    std::wstring from = QDir::toNativeSeparators(path).toStdWString();
    from.push_back(L'\0');
    from.push_back(L'\0');

    SHFILEOPSTRUCTW operation;
    ZeroMemory(&operation, sizeof(operation));
    operation.wFunc = FO_DELETE;
    operation.pFrom = from.c_str();
    operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION
                     | FOF_NOERRORUI | FOF_SILENT;

    const int result = SHFileOperationW(&operation);
    if (result == 0 && !operation.fAnyOperationsAborted) return true;
    setError(errorMessage, KnowledgeBase::tr("无法移入回收站：%1").arg(path));
    return false;
#elif defined(Q_OS_MACOS)
    const QDir trashDir(QDir::homePath() + QStringLiteral("/.Trash"));
    const QString target = KnowledgeBase::uniqueChildPath(
        trashDir.absolutePath(), QFileInfo(path).fileName(), QString());
    if (QFile::rename(path, target)) return true;
    setError(errorMessage, KnowledgeBase::tr("无法移入回收站：%1").arg(path));
    return false;
#else
    // Linux/Unix：优先调用桌面环境提供的 gio
    QProcess process;
    process.start(QStringLiteral("gio"), {QStringLiteral("trash"), path});
    if (process.waitForStarted(3000) && process.waitForFinished(15000)
        && process.exitStatus() == QProcess::NormalExit
        && process.exitCode() == 0) {
        return true;
    }
    setError(errorMessage,
             KnowledgeBase::tr("无法移入回收站：%1（请安装 gio 或升级到 Qt 5.15+）").arg(path));
    return false;
#endif
}

} // namespace

KnowledgeBase::KnowledgeBase(QObject *parent)
    : QObject(parent)
{
}

bool KnowledgeBase::open(const QString &rootPath, QString *errorMessage)
{
    if (rootPath.trimmed().isEmpty()) {
        setError(errorMessage, tr("目录路径不能为空"));
        return false;
    }

    const QFileInfo info(rootPath);
    if (!info.exists()) {
        setError(errorMessage, tr("目录不存在：%1").arg(rootPath));
        return false;
    }
    if (!info.isDir()) {
        setError(errorMessage, tr("所选路径不是目录：%1").arg(rootPath));
        return false;
    }

    QString canonical = info.canonicalFilePath();
    if (canonical.isEmpty()) canonical = normalizedPath(rootPath);

    if (!QFileInfo(canonical).isReadable() || !QDir(canonical).isReadable()) {
        setError(errorMessage, tr("目录不可读：%1").arg(canonical));
        return false;
    }

    m_rootPath = QDir::fromNativeSeparators(canonical);
    emit opened(m_rootPath);
    return true;
}

void KnowledgeBase::close()
{
    if (m_rootPath.isEmpty()) return;
    m_rootPath.clear();
    emit closed();
}

bool KnowledgeBase::isOpen() const
{
    return !m_rootPath.isEmpty();
}

QString KnowledgeBase::rootPath() const
{
    return m_rootPath;
}

QString KnowledgeBase::name() const
{
    if (m_rootPath.isEmpty()) return QString();
    const QString name = QFileInfo(m_rootPath).fileName();
    return name.isEmpty() ? m_rootPath : name;
}

bool KnowledgeBase::isInsideRoot(const QString &path) const
{
    if (m_rootPath.isEmpty() || path.isEmpty()) return false;

    const QString root = normalizedPath(m_rootPath);
    const QString target = normalizedPath(path);
    const Qt::CaseSensitivity cs = pathCaseSensitivity();

    if (target.compare(root, cs) == 0) return true;

    QString prefix = root;
    if (prefix.endsWith(QLatin1Char('/'))) {
        // 根为 "/" 时前缀保持 "/"
        if (prefix.size() > 1) prefix.chop(1);
    }
    prefix += QLatin1Char('/');
    return target.startsWith(prefix, cs);
}

QString KnowledgeBase::sanitizeName(const QString &name, const QString &fallback)
{
    QString result = name.trimmed();
    static const QRegularExpression illegalPattern(QStringLiteral("[\\\\/:*?\"<>|]"));
    static const QRegularExpression controlPattern(QStringLiteral("[\\x00-\\x1f]"));
    result.replace(illegalPattern, QStringLiteral("_"));
    result.remove(controlPattern);
    result = result.trimmed();

#ifdef Q_OS_WIN
    while (result.endsWith(QLatin1Char('.')) || result.endsWith(QLatin1Char(' '))) {
        result.chop(1);
    }
#endif

    if (result.isEmpty() || result == QStringLiteral(".") || result == QStringLiteral("..")) {
        return fallback;
    }
    return result;
}

bool KnowledgeBase::validateParentDir(const QString &parentDir, QString *errorMessage) const
{
    if (!isOpen()) {
        setError(errorMessage, tr("尚未打开知识库"));
        return false;
    }
    if (!isInsideRoot(parentDir)) {
        setError(errorMessage, tr("目标路径不在知识库内"));
        return false;
    }
    const QFileInfo info(parentDir);
    if (!info.exists() || !info.isDir()) {
        setError(errorMessage, tr("目录不存在：%1").arg(parentDir));
        return false;
    }
    if (!info.isWritable()) {
        setError(errorMessage, tr("目录不可写：%1").arg(parentDir));
        return false;
    }
    return true;
}

bool KnowledgeBase::createNote(const QString &parentDir,
                               const QString &baseName,
                               QString *createdPath,
                               QString *errorMessage)
{
    if (!validateParentDir(parentDir, errorMessage)) return false;

    QString name = sanitizeName(baseName, tr("未命名"));
    QString suffix;
    if (MarkdownUtils::isMarkdownFile(name)) {
        suffix = QStringLiteral(".") + QFileInfo(name).suffix();
        name = name.left(name.size() - suffix.size());
    } else {
        suffix = QStringLiteral(".md");
    }
    if (name.trimmed().isEmpty()) name = tr("未命名");

    const QString path = uniqueChildPath(parentDir, name, suffix);
    const QString title = QFileInfo(path).completeBaseName();
    const QString content = QStringLiteral("# %1\n\n").arg(title);

    if (!saveTextFile(path, content, errorMessage)) return false;
    if (createdPath) *createdPath = path;
    return true;
}

bool KnowledgeBase::createFolder(const QString &parentDir,
                                 const QString &baseName,
                                 QString *createdPath,
                                 QString *errorMessage)
{
    if (!validateParentDir(parentDir, errorMessage)) return false;

    const QString name = sanitizeName(baseName, tr("新建文件夹"));
    const QString path = uniqueChildPath(parentDir, name, QString());

    QDir dir(parentDir);
    if (!dir.mkdir(name)) {
        setError(errorMessage, tr("无法创建目录：%1").arg(path));
        return false;
    }
    if (createdPath) *createdPath = path;
    return true;
}

bool KnowledgeBase::renameEntry(const QString &path,
                                const QString &newName,
                                QString *newPath,
                                QString *errorMessage)
{
    if (!isOpen()) {
        setError(errorMessage, tr("尚未打开知识库"));
        return false;
    }
    if (!isInsideRoot(path)) {
        setError(errorMessage, tr("目标路径不在知识库内"));
        return false;
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        setError(errorMessage, tr("路径不存在：%1").arg(path));
        return false;
    }
    if (normalizedPath(path).compare(normalizedPath(m_rootPath), pathCaseSensitivity()) == 0) {
        setError(errorMessage, tr("不能重命名知识库根目录"));
        return false;
    }

    QString name = sanitizeName(newName, QString());
    if (name.isEmpty()) {
        setError(errorMessage, tr("名称不能为空或仅包含非法字符"));
        return false;
    }
    if (info.isFile() && MarkdownUtils::isMarkdownFile(path)
        && !MarkdownUtils::isMarkdownFile(name)) {
        name += QStringLiteral(".md");
    }

    const QString target = QDir(info.absolutePath()).filePath(name);
    if (normalizedPath(target).compare(normalizedPath(path), pathCaseSensitivity()) == 0) {
        if (newPath) *newPath = path;
        return true;
    }
    if (QFileInfo::exists(target)) {
        setError(errorMessage, tr("目标已存在：%1").arg(target));
        return false;
    }
    if (!QFile::rename(path, target)) {
        setError(errorMessage, tr("无法重命名：%1").arg(path));
        return false;
    }

    if (newPath) *newPath = target;
    return true;
}

bool KnowledgeBase::deleteEntry(const QString &path, QString *errorMessage)
{
    if (!isOpen()) {
        setError(errorMessage, tr("尚未打开知识库"));
        return false;
    }
    if (!isInsideRoot(path)) {
        setError(errorMessage, tr("目标路径不在知识库内"));
        return false;
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        setError(errorMessage, tr("路径不存在：%1").arg(path));
        return false;
    }
    if (normalizedPath(path).compare(normalizedPath(m_rootPath), pathCaseSensitivity()) == 0) {
        setError(errorMessage, tr("不能删除知识库根目录"));
        return false;
    }

    return movePathToTrash(path, errorMessage);
}

bool KnowledgeBase::loadTextFile(const QString &filePath,
                                 QString *text,
                                 QString *errorMessage)
{
    if (!text) {
        setError(errorMessage, tr("内部错误：输出参数为空"));
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(errorMessage, tr("无法读取文件：%1").arg(filePath));
        return false;
    }
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        setError(errorMessage, tr("读取文件失败：%1").arg(filePath));
        return false;
    }
    *text = QString::fromUtf8(data);
    return true;
}

bool KnowledgeBase::saveTextFile(const QString &filePath,
                                 const QString &text,
                                 QString *errorMessage)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(errorMessage, tr("无法写入文件：%1").arg(filePath));
        return false;
    }

    const QByteArray data = text.toUtf8();
    if (file.write(data) != data.size()) {
        file.cancelWriting();
        setError(errorMessage, tr("写入文件失败：%1").arg(filePath));
        return false;
    }
    if (!file.commit()) {
        setError(errorMessage, tr("保存文件失败：%1").arg(filePath));
        return false;
    }
    return true;
}

QString KnowledgeBase::uniqueChildPath(const QString &parentDir,
                                       const QString &baseName,
                                       const QString &suffix)
{
    const QDir dir(parentDir);
    QString candidate = baseName + suffix;
    if (!QFileInfo::exists(dir.filePath(candidate))) {
        return dir.filePath(candidate);
    }

    for (int index = 2; index < 10000; ++index) {
        candidate = QStringLiteral("%1 %2%3").arg(baseName).arg(index).arg(suffix);
        if (!QFileInfo::exists(dir.filePath(candidate))) {
            return dir.filePath(candidate);
        }
    }

    candidate = QStringLiteral("%1 %2%3")
                    .arg(baseName)
                    .arg(QDateTime::currentMSecsSinceEpoch())
                    .arg(suffix);
    return dir.filePath(candidate);
}
