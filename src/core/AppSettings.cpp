#include "core/AppSettings.h"

namespace {

const QString kLastRootKey = QStringLiteral("kb/lastRoot");
const QString kSessionTabsKey = QStringLiteral("session/openTabs");
const QString kSessionCurrentTabKey = QStringLiteral("session/currentTab");
const QString kThemeKey = QStringLiteral("ui/theme");
const QString kLanguageKey = QStringLiteral("ui/language");
const QString kPreviewVisibleKey = QStringLiteral("editor/previewVisible");
const QString kEditorFontSizeKey = QStringLiteral("editor/fontSize");
const QString kWindowGeometryKey = QStringLiteral("window/geometry");
const QString kWindowStateKey = QStringLiteral("window/state");

} // namespace

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
    , m_settings(QStringLiteral("My_KnowleageBase"), QStringLiteral("My_KnowleageBase"))
{
}

QString AppSettings::lastRootPath() const
{
    return m_settings.value(kLastRootKey, QString()).toString();
}

void AppSettings::setLastRootPath(const QString &path)
{
    m_settings.setValue(kLastRootKey, path);
}

QStringList AppSettings::sessionTabs() const
{
    return m_settings.value(kSessionTabsKey, QStringList()).toStringList();
}

void AppSettings::setSessionTabs(const QStringList &paths)
{
    m_settings.setValue(kSessionTabsKey, paths);
}

int AppSettings::sessionCurrentTab() const
{
    return m_settings.value(kSessionCurrentTabKey, 0).toInt();
}

void AppSettings::setSessionCurrentTab(int index)
{
    m_settings.setValue(kSessionCurrentTabKey, index);
}

QString AppSettings::theme() const
{
    return m_settings.value(kThemeKey, QStringLiteral("light")).toString();
}

void AppSettings::setTheme(const QString &theme)
{
    m_settings.setValue(kThemeKey, theme);
}

QString AppSettings::language() const
{
    return m_settings.value(kLanguageKey, QStringLiteral("system")).toString();
}

void AppSettings::setLanguage(const QString &language)
{
    m_settings.setValue(kLanguageKey, language);
}

bool AppSettings::previewVisible() const
{
    return m_settings.value(kPreviewVisibleKey, true).toBool();
}

void AppSettings::setPreviewVisible(bool visible)
{
    m_settings.setValue(kPreviewVisibleKey, visible);
}

bool AppSettings::sourceVisible() const
{
    return m_settings.value(QStringLiteral("editor/sourceVisible"), true).toBool();
}

void AppSettings::setSourceVisible(bool visible)
{
    m_settings.setValue(QStringLiteral("editor/sourceVisible"), visible);
}

QString AppSettings::previewBackend() const
{
    return m_settings.value(QStringLiteral("editor/previewBackend"),
                            QStringLiteral("native")).toString();
}

void AppSettings::setPreviewBackend(const QString &backend)
{
    m_settings.setValue(QStringLiteral("editor/previewBackend"), backend);
}

int AppSettings::editorFontSize() const
{
    return m_settings.value(kEditorFontSizeKey, 11).toInt();
}

void AppSettings::setEditorFontSize(int size)
{
    m_settings.setValue(kEditorFontSizeKey, size);
}

QByteArray AppSettings::windowGeometry() const
{
    return m_settings.value(kWindowGeometryKey).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray &geometry)
{
    m_settings.setValue(kWindowGeometryKey, geometry);
}

QByteArray AppSettings::windowState() const
{
    return m_settings.value(kWindowStateKey).toByteArray();
}

void AppSettings::setWindowState(const QByteArray &state)
{
    m_settings.setValue(kWindowStateKey, state);
}

void AppSettings::sync()
{
    m_settings.sync();
}
