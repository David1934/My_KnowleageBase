#ifndef TRANSLATIONMANAGER_H
#define TRANSLATIONMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QTranslator;

// 多语言管理：负责加载、切换和卸载 Qt 的 .qm 翻译文件。
// 语言代码采用 "语言_地区" 形式，例如 en、zh_CN、zh_TW。
class TranslationManager : public QObject
{
    Q_OBJECT

public:
    struct Language {
        QString code;        // 语言代码，对应 mkb_<code>.qm
        QString nativeName;  // 用该语言自身显示的名称，不参与翻译
    };

    explicit TranslationManager(QObject *parent = nullptr);

    // 源码中直接书写的主语言，不需要加载 .qm
    static QString sourceLanguage();

    // 当前支持的语言列表，新增语言时在此登记
    static QVector<Language> supportedLanguages();

    // 根据系统区域设置解析出受支持的语言代码
    static QString systemLanguageCode();

    // 读取保存的语言设置并加载；支持 MKB_LANG 环境变量覆盖，便于测试
    void loadSaved();

    // 加载指定语言；成功返回 true
    bool load(const QString &code);

    QString currentLanguage() const;
    bool isTranslationLoaded() const;

signals:
    void languageChanged(const QString &code);

private:
    static QStringList translationDirectories();
    static bool loadTranslation(QTranslator *translator, const QString &code);

    QTranslator *m_translator = nullptr;
    QString m_currentLanguage;
};

#endif // TRANSLATIONMANAGER_H
