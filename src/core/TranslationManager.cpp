#include "core/TranslationManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

namespace {

const QString kLanguageKey = QStringLiteral("ui/language");
const QString kSystemValue = QStringLiteral("system");

} // namespace

TranslationManager::TranslationManager(QObject *parent)
    : QObject(parent)
{
}

QString TranslationManager::sourceLanguage()
{
    return QStringLiteral("zh_CN");
}

QVector<TranslationManager::Language> TranslationManager::supportedLanguages()
{
    return {
        {QStringLiteral("en"), QStringLiteral("English")},
        {QStringLiteral("zh_CN"), QStringLiteral("简体中文")},
        {QStringLiteral("zh_TW"), QStringLiteral("繁體中文")},
    };
}

QString TranslationManager::systemLanguageCode()
{
    const QString name = QLocale::system().name();
    if (name.startsWith(QLatin1String("zh"), Qt::CaseInsensitive)) {
        if (name.contains(QLatin1String("TW"), Qt::CaseInsensitive)
            || name.contains(QLatin1String("HK"), Qt::CaseInsensitive)
            || name.contains(QLatin1String("MO"), Qt::CaseInsensitive)) {
            return QStringLiteral("zh_TW");
        }
        return QStringLiteral("zh_CN");
    }
    return QStringLiteral("en");
}

void TranslationManager::loadSaved()
{
    QSettings settings;
    QString code = settings.value(kLanguageKey, kSystemValue).toString();

    const QString overrideCode = qEnvironmentVariable("MKB_LANG");
    if (!overrideCode.isEmpty()) code = overrideCode;

    if (code.isEmpty() || code == kSystemValue) code = systemLanguageCode();
    load(code);
}

bool TranslationManager::load(const QString &code)
{
    if (code.isEmpty()) return false;

    // 已经是目标语言时无需重复安装，避免多余的语言切换通知
    if (code == m_currentLanguage && (code == sourceLanguage() || m_translator)) {
        return true;
    }

    // 源语言直接使用代码中的字符串，卸载翻译器即可
    if (code == sourceLanguage()) {
        if (m_translator) {
            QCoreApplication::removeTranslator(m_translator);
            delete m_translator;
            m_translator = nullptr;
        }
        m_currentLanguage = code;
        emit languageChanged(code);
        return true;
    }

    // 先加载到临时对象，失败时保持当前语言不变
    auto *candidate = new QTranslator(this);
    if (!loadTranslation(candidate, code)) {
        delete candidate;
        return false;
    }

    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator);
        delete m_translator;
    }
    m_translator = candidate;
    QCoreApplication::installTranslator(m_translator);

    m_currentLanguage = code;
    emit languageChanged(code);
    return true;
}

QString TranslationManager::currentLanguage() const
{
    return m_currentLanguage;
}

bool TranslationManager::isTranslationLoaded() const
{
    return m_translator != nullptr;
}

QStringList TranslationManager::translationDirectories()
{
    QStringList directories;
    directories << QStringLiteral(":/i18n");

#ifdef MKB_TRANSLATIONS_DIR
    directories << QString::fromUtf8(MKB_TRANSLATIONS_DIR);
#endif

    const QString appDir = QCoreApplication::applicationDirPath();
    directories << appDir + QStringLiteral("/translations")
                << appDir + QStringLiteral("/../translations")
                << QDir::currentPath() + QStringLiteral("/translations");

    directories.removeDuplicates();
    return directories;
}

bool TranslationManager::loadTranslation(QTranslator *translator, const QString &code)
{
    const QString baseName = QStringLiteral("mkb_") + code;
    const QStringList directories = translationDirectories();
    for (const QString &directory : directories) {
        if (translator->load(baseName, directory)) return true;
    }
    return false;
}
