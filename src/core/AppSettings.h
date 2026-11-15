#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QByteArray>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>

// 应用配置与会话持久化
class AppSettings : public QObject
{
    Q_OBJECT

public:
    explicit AppSettings(QObject *parent = nullptr);

    QString lastRootPath() const;
    void setLastRootPath(const QString &path);

    QStringList sessionTabs() const;
    void setSessionTabs(const QStringList &paths);
    int sessionCurrentTab() const;
    void setSessionCurrentTab(int index);

    QString theme() const;
    void setTheme(const QString &theme);

    QString language() const;
    void setLanguage(const QString &language);

    bool previewVisible() const;
    void setPreviewVisible(bool visible);

    bool sourceVisible() const;
    void setSourceVisible(bool visible);

    QString previewBackend() const;
    void setPreviewBackend(const QString &backend);

    int editorFontSize() const;
    void setEditorFontSize(int size);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);
    QByteArray windowState() const;
    void setWindowState(const QByteArray &state);

    void sync();

private:
    QSettings m_settings;
};

#endif // APPSETTINGS_H
