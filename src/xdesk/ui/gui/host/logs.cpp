/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/11/2026 by @author Tsukini

File Name:
##  @file logs.cpp

File Description:
##  Logs page: the audit log
\**************************************************************/

#ifdef _WIN32
    #include <windows.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/host/HostWindow.hpp"
#include "xdesk/ui/gui/host/Widgets.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/video/AvCodec.hpp"
#include "xdesk/video/H264.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include <qrcodegen/qrcodegen.hpp>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QHeaderView>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QDateTime>
#include <QUrl>

//----------------------------------------------------------------//
// Logs
QWidget* xdesk::ui::gui::HostWindow::buildLogs_(void)
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QPushButton* open = make_button("Open the folder", "ghost", "logs");
    QWidget* body = nullptr;
    QFrame* card = nullptr;
    QVBoxLayout* bodyLayout = nullptr;

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);
    layout->addWidget(make_page_head("Logs", "Audit trail of every connection, decision, input and terminal command (jsonl, one file per day). Double click an entry for its details."));
    this->_logLevel = new QComboBox();
    this->_logLevel->addItems({"all levels", "info", "warn", "alert"});
    this->_logCategory = new QComboBox();
    this->_logCategory->addItems({"all categories", "server", "auth", "session", "input", "terminal", "tamper", "device", "settings"});
    this->_logSearch = new QLineEdit();
    this->_logSearch->setPlaceholderText("Search (session, address, text)...");
    this->_logSearch->setClearButtonEnabled(true);
    this->_logSearch->setMinimumWidth(240);
    card = make_panel("Entries", body, {this->_logLevel, this->_logCategory, this->_logSearch, open});
    bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    this->_logs = new QTreeWidget();
    this->_logs->setHeaderLabels({"TIME", "LEVEL", "CATEGORY", "SESSION", "MESSAGE"});
    this->_logs->setRootIsDecorated(false);
    this->_logs->setAlternatingRowColors(true);
    this->_logs->setUniformRowHeights(true);
    this->_logs->setFrameShape(QFrame::NoFrame);
    this->_logs->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    this->_logs->header()->setStretchLastSection(true);
    this->_logs->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    Theme::decorate(this->_logs);
    bodyLayout->addWidget(this->_logs);
    layout->addWidget(card, 1);
    QObject::connect(this->_logLevel, &QComboBox::currentIndexChanged, this, &HostWindow::filterLogs_);
    QObject::connect(this->_logCategory, &QComboBox::currentIndexChanged, this, &HostWindow::filterLogs_);
    QObject::connect(this->_logSearch, &QLineEdit::textChanged, this, &HostWindow::filterLogs_);
    QObject::connect(open, &QPushButton::clicked, this, []() {QDesktopServices::openUrl(QUrl::fromLocalFile(core::Config::logDir()));});
    QObject::connect(this->_logs, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, const int) {
        QMessageBox::information(this, "Log entry", QString::fromUtf8(QJsonDocument(QJsonDocument::fromJson(item->data(0, Qt::UserRole).toByteArray()).object()).toJson(QJsonDocument::Indented)));
    });
    return page;
}

void xdesk::ui::gui::HostWindow::addLog_(const QJsonObject& entry)
{
    QTreeWidgetItem* item = new QTreeWidgetItem({
        QDateTime::fromMSecsSinceEpoch(entry.value("ts").toInteger()).toString("MM-dd HH:mm:ss"), entry.value("level").toString(),
        entry.value("cat").toString(), entry.value("session").toString(), entry.value("msg").toString()});
    const QString level = entry.value("level").toString();

    item->setData(0, Qt::UserRole, QJsonDocument(entry).toJson(QJsonDocument::Compact));
    if (level == "alert") item->setForeground(1, Theme::palette().danger);
    else if (level == "warn") item->setForeground(1, Theme::palette().warning);
    this->_logs->insertTopLevelItem(0, item);
    while (this->_logs->topLevelItemCount() > 3000)
        delete this->_logs->takeTopLevelItem(this->_logs->topLevelItemCount() - 1);
    item->setHidden(false);
    if (this->_logLevel->currentIndex() > 0 || this->_logCategory->currentIndex() > 0 || !this->_logSearch->text().isEmpty()) this->filterLogs_();
}

void xdesk::ui::gui::HostWindow::filterLogs_(void)
{
    const QString level = this->_logLevel->currentIndex() > 0 ? this->_logLevel->currentText() : QString();
    const QString category = this->_logCategory->currentIndex() > 0 ? this->_logCategory->currentText() : QString();
    const QString search = this->_logSearch->text();

    for (int i = 0; i < this->_logs->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = this->_logs->topLevelItem(i);
        const bool visible = (level.isEmpty() || item->text(1) == level) && (category.isEmpty() || item->text(2) == category)
            && (search.isEmpty() || QString::fromUtf8(item->data(0, Qt::UserRole).toByteArray()).contains(search, Qt::CaseInsensitive));
        item->setHidden(!visible);
    }
}
