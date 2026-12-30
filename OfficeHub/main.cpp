#include "Core/I18n.h"
#include "OfficeHub/Hub.h"
#include <QApplication>
#include <QFont>
#include <QSettings>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Simhi"));
    QApplication::setApplicationName(QStringLiteral("Simhi Office"));
    Simhi::I18n::applyLanguage(QSettings().value(QStringLiteral("lang/display"), QStringLiteral("Tiếng Việt (vi-VN)")).toString());
    app.setFont(QFont(QStringLiteral("Sans Serif"), 10));
    app.setStyleSheet(QStringLiteral(R"(
        QWidget#hubRoot, QWidget#hubMain { background: #f8fafc; color: #0f172a; }
        QFrame#hubSidebar { background: #1e293b; border: none; }
        QLabel#hubBrand { color: #ffffff; font-size: 15px; font-weight: 700; background: transparent; }
        QLabel#hubSidebarFoot { color: #4ade80; font-size: 11px; background: transparent; }
        QLabel#hubSidebarVer { color: #94a3b8; font-size: 11px; background: transparent; }
        QPushButton#hubNavActive, QPushButton#hubNav, QPushButton#hubOpenSidebar {
            text-align: left; padding: 9px 12px; border-radius: 7px; border: none; font-size: 13px;
        }
        QPushButton#hubNavActive { background: #334155; color: #ffffff; font-weight: 600; }
        QPushButton#hubNav { background: transparent; color: #cbd5e1; }
        QPushButton#hubNav:hover { background: #293548; color: #ffffff; }
        QPushButton#hubOpenSidebar { background: #2563eb; color: #ffffff; font-weight: 600; text-align: center; }
        QPushButton#hubOpenSidebar:hover { background: #1d4ed8; }
        QLabel#hubHero { color: #0f172a; font-size: 26px; font-weight: 700; background: transparent; }
        QLabel#hubSubtitle { color: #64748b; font-size: 13px; background: transparent; }
        QLabel#hubSection { color: #1e293b; font-size: 14px; font-weight: 700; background: transparent; }
        QLabel#hubCardTitle { color: #0f172a; font-size: 16px; font-weight: 700; background: transparent; border: none; }
        QLabel#hubCardDesc { color: #64748b; font-size: 12px; background: transparent; border: none; }
        QLineEdit#hubSearch { background: #ffffff; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 6px; padding: 5px 10px; font-size: 12px; }
        QLineEdit#hubSearch:focus { border-color: #2563eb; }
        QPushButton#hubGhostBtn { background: transparent; color: #64748b; border: 1px solid #e2e8f0; border-radius: 6px; padding: 5px 12px; font-size: 12px; }
        QPushButton#hubGhostBtn:hover { background: #f1f5f9; color: #0f172a; }
        QListWidget#hubRecentList { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px; padding: 6px; outline: none; }
        QListWidget#hubRecentList::item { padding: 10px 12px; border-radius: 7px; color: #1e293b; }
        QListWidget#hubRecentList::item:hover { background: #f1f5f9; }
        QListWidget#hubRecentList::item:selected { background: #eff6ff; color: #1e3a8a; }
    )"));
    Hub hub;
    hub.show();
    return app.exec();
}
