#include "ui/MainWindow.h"

#include "core/TranslationManager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QSize>
#include <QStyle>
#include <QStyleFactory>

namespace {

// 多尺寸应用图标（资源由 resources/mkb.qrc 提供）
QIcon applicationIcon()
{
    QIcon icon;
    const int sizes[] = {16, 24, 32, 48, 64, 128, 256};
    for (int size : sizes) {
        icon.addFile(QStringLiteral(":/icons/app_%1.png").arg(size), QSize(size, size));
    }
    return icon;
}

} // namespace

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("My_KnowleageBase"));
    QApplication::setOrganizationName(QStringLiteral("My_KnowleageBase"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setWindowIcon(applicationIcon());

    if (QStyle *fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        QApplication::setStyle(fusion);
    }

    // 翻译器必须在创建任何界面之前安装
    TranslationManager translations;
    translations.loadSaved();

    MainWindow window(&translations);
    window.show();
    return app.exec();
}
