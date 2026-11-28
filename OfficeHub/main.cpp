#include "OfficeHub/Hub.h"
#include <QApplication>
#include <QFont>
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Simhi")); QApplication::setApplicationName(QStringLiteral("Simhi Office"));
    app.setFont(QFont(QStringLiteral("Sans Serif"), 10));
    app.setStyleSheet(QStringLiteral(R"(
        QMainWindow, QWidget { background: #f6f7fb; color: #20263a; }
        #eyebrow { color: #6475a6; font-size: 10px; font-weight: 700; letter-spacing: 2px; }
        #hero { color: #19233d; font-size: 32px; font-weight: 700; }
        #subtitle, #foot { color: #74809b; }
        #section { font-size: 16px; font-weight: 700; }
        QPushButton#card { text-align: left; padding: 20px; border: 1px solid #e0e5f0; border-radius: 10px; background: white; color: #283b6c; font-weight: 700; }
        QPushButton#card:hover { border-color: #7d90d5; background: #f0f3ff; }
        QPushButton#open { padding: 8px 16px; background: #374c91; color: white; border: 0; border-radius: 6px; }
        QListWidget, QTextEdit, QTableWidget { background: white; border: 1px solid #e0e5f0; border-radius: 6px; padding: 5px; selection-background-color: #dce5ff; selection-color: #20263a; }
        QListWidget::item { padding: 10px; }
        QToolBar { spacing: 8px; padding: 6px; border: none; }
        QToolButton { padding: 6px; border-radius: 4px; }
        QToolButton:hover, QToolButton:checked { background: #dce5ff; }
    )"));
    Hub hub; hub.show(); return app.exec();
}
