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
##  @file settings.cpp

File Description:
##  Settings page
\**************************************************************/

#ifdef _WIN32
    #include <windows.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/host/HostWindow.hpp"
#include "xdesk/ui/gui/host/Widgets.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/video/AvCodec.hpp"
#include "xdesk/video/H264.hpp"
#include <qrcodegen/qrcodegen.hpp>
#include <QFormLayout>
#include <QMessageBox>
#include <QScrollArea>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <algorithm>

//----------------------------------------------------------------//
// Settings
void xdesk::ui::gui::HostWindow::fillNetworkForm_(QFormLayout* form)
{
    this->_setPort = new QSpinBox();
    this->_setPort->setRange(1, 65535);
    this->_setBind = new QLineEdit();
    this->_setExposure = make_exposure_box();
    this->_setPublicHost = new QLineEdit();
    this->_setPublicHost->setPlaceholderText("my.domain.tld (manual exposure)");
    this->_setDiscovery = new QCheckBox("Announce on the LAN (xdesk scan)");
    this->_setUdp = new QCheckBox("Video over encrypted UDP for the native viewers and the Android app (faster on lossy links)");
    this->_setLanes = new QCheckBox("Extra sockets for the web viewers when one connection holds the video back");
    form->addRow(make_label("Port", "muted"), this->_setPort);
    form->addRow(make_label("Listen on", "muted"), this->_setBind);
    form->addRow(make_label("Exposure", "muted"), this->_setExposure);
    form->addRow(make_label("Public address", "muted"), this->_setPublicHost);
    form->addRow("", this->_setDiscovery);
    form->addRow("", this->_setUdp);
    form->addRow("", this->_setLanes);
}

void xdesk::ui::gui::HostWindow::fillStreamForm_(QFormLayout* form)
{
    QLabel* streamHint = make_label("Lower = less bandwidth and CPU on this PC. Resolution caps the frames sent (a viewer can ask for less, never for more).", "muted");

    this->_setFps = new QSpinBox();
    this->_setFps->setRange(1, 120);
    this->_setFps->setSuffix(" fps");
    this->_setResolution = new QComboBox();
    for (const QPair<QString, int>& preset: QList<QPair<QString, int>>{{"Screen size (native)", 0}, {"1440p", 1440}, {"1080p - Full HD", 1080}, {"720p - HD", 720}, {"480p", 480}, {"360p", 360}, {"240p", 240}, {"144p", 144}})
        this->_setResolution->addItem(preset.first, preset.second);
    this->_setQuality = new QComboBox();
    for (const QPair<QString, int>& preset: QList<QPair<QString, int>>{{"Low - 40 (blurry text, very light)", 40}, {"Medium - 55", 55}, {"High - 70 (default)", 70}, {"Very high - 85", 85}, {"Maximum - 100 (heavy)", 100}})
        this->_setQuality->addItem(preset.first, preset.second);
    streamHint->setWordWrap(true);
    this->_setLanguage = new QComboBox();
    this->_setLanguage->addItems({"en", "fr"});
    this->_setMinimized = new QCheckBox("Start in the tray");
    form->addRow(make_label("Max FPS", "muted"), this->_setFps);
    form->addRow(make_label("Resolution", "muted"), this->_setResolution);
    this->_setAutoResolution = new QCheckBox("Automatic resolution (slow links)");
    this->_setAutoResolution->setToolTip("A viewer whose link cannot follow even at the lowest quality gets a lower resolution, raised again once the link is calm");
    form->addRow("", this->_setAutoResolution);
    this->_setH264 = new QCheckBox("Video for far viewers");
    this->_setH264->setToolTip("While the link of a viewer is the bottleneck, the large moves (video, dragged windows) go as video: far fewer bytes, then the screen is sent again sharp once still. openh264: " + platform::h264_library());
    form->addRow("", this->_setH264);
    this->_setHardwareVideo = new QCheckBox("Encode the video on the GPU");
    this->_setHardwareVideo->setToolTip(platform::av_available() ? "NVENC, Quick Sync or VA-API through " + platform::av_library() + ": 4K at 60 fps with almost no CPU (openh264 otherwise, up to 1920 x 1200)" : "Needs the FFmpeg 8 libraries (" + platform::av_library() + "): openh264 meanwhile");
    form->addRow("", this->_setHardwareVideo);
    this->_setVideoCodec = new QComboBox();
    this->_setVideoCodec->addItem("Automatic (AV1, HEVC, then H.264)", "auto");
    this->_setVideoCodec->addItem("H.264 first", "h264");
    this->_setVideoCodec->addItem("HEVC first", "hevc");
    this->_setVideoCodec->addItem("AV1 first", "av1");
    this->_setVideoCodec->setToolTip("Codec tried first on the GPU: the first one the GPU encodes and the viewer decodes is used");
    form->addRow(make_label("Video codec", "muted"), this->_setVideoCodec);
    form->addRow(make_label("Image quality", "muted"), this->_setQuality);
    form->addRow(streamHint);
    form->addRow(make_label("Language", "muted"), this->_setLanguage);
    form->addRow("", this->_setMinimized);
}

void xdesk::ui::gui::HostWindow::fillAccessForm_(QFormLayout* form)
{
    this->_setCodeLength = new QSpinBox();
    this->_setCodeLength->setRange(6, 24);
    this->_setCodeLifetime = new QSpinBox();
    this->_setCodeLifetime->setRange(0, 86400);
    this->_setCodeLifetime->setSuffix(" s");
    this->_setApproval = new QComboBox();
    this->_setApproval->addItems({"untrusted", "always", "never"});
    this->_setMaxSessions = new QSpinBox();
    this->_setMaxSessions->setRange(1, 64);
    this->_setMaxFailures = new QSpinBox();
    this->_setMaxFailures->setRange(1, 100);
    this->_setIdle = new QSpinBox();
    this->_setIdle->setRange(0, 86400);
    this->_setIdle->setSuffix(" s");
    this->_setAllowControl = new QCheckBox("Allow keyboard && mouse control");
    this->_setAllowTerminal = new QCheckBox("Allow remote terminals");
    this->_setAllowClipboard = new QCheckBox("Allow the shared clipboard");
    this->_setAllowWeb = new QCheckBox("Allow browsers and the android app");
    this->_setViewOnly = new QCheckBox("New sessions start view only");
    this->_setBanOnTamper = new QCheckBox("Automatic bans (tamper, unclean stop, wrong codes)");
    this->_setBanOnTamper->setToolTip("On (default): a session touching xdesk, the sessions with control when xdesk stops uncleanly, and an address typing too many wrong codes are banned. Off: they are only disconnected / refused (and the code renewed)");
    this->_setFocusRequest = new QCheckBox("Viewers may ask the control back (panel focused)");
    this->_setFocusRequest->setToolTip("The remote control pauses while this panel has the focus; a viewer may ask it back, granted after the delay unless refused here");
    this->_setFocusDelay = new QSpinBox();
    this->_setFocusDelay->setRange(5, 3600);
    this->_setFocusDelay->setSingleStep(5);
    this->_setFocusDelay->setSuffix(" s");
    this->_setShell = new QLineEdit();
    this->_setShell->setPlaceholderText("default shell");
    form->addRow(make_label("Code length", "muted"), this->_setCodeLength);
    form->addRow(make_label("Code lifetime", "muted"), this->_setCodeLifetime);
    form->addRow(make_label("Ask before accepting", "muted"), this->_setApproval);
    form->addRow(make_label("Max sessions", "muted"), this->_setMaxSessions);
    form->addRow(make_label("Failures before ban", "muted"), this->_setMaxFailures);
    form->addRow(make_label("Idle kick", "muted"), this->_setIdle);
    form->addRow("", this->_setAllowControl);
    form->addRow("", this->_setAllowTerminal);
    form->addRow("", this->_setAllowClipboard);
    form->addRow("", this->_setAllowWeb);
    form->addRow("", this->_setViewOnly);
    form->addRow("", this->_setBanOnTamper);
    form->addRow("", this->_setFocusRequest);
    form->addRow(make_label("Control given back after", "muted"), this->_setFocusDelay);
    form->addRow(make_label("Terminal shell", "muted"), this->_setShell);
}

QWidget* xdesk::ui::gui::HostWindow::buildSettings_(void)
{
    QScrollArea* scroll = new QScrollArea();
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QBoxLayout* columns = new QBoxLayout(QBoxLayout::LeftToRight);
    QWidget* networkBody = nullptr;
    QWidget* accessBody = nullptr;
    QWidget* streamBody = nullptr;
    QFrame* networkCard = make_panel("Network", networkBody);
    QFrame* accessCard = make_panel("Access & security", accessBody);
    QFrame* streamCard = make_panel("Stream & interface", streamBody);
    QFormLayout* network = new QFormLayout(networkBody);
    QFormLayout* access = new QFormLayout(accessBody);
    QFormLayout* stream = new QFormLayout(streamBody);
    QVBoxLayout* left = new QVBoxLayout();
    QHBoxLayout* save = new QHBoxLayout();

    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    layout->setContentsMargins(0, 0, 4, 0);
    layout->setSpacing(16);
    layout->addWidget(make_page_head("Settings", "Saved in config.json. Changing them needs the person in front of the PC (locked while a remote session has control)."));
    for (QFormLayout* form: {network, access, stream}) {
        form->setContentsMargins(18, 14, 18, 16);
        form->setVerticalSpacing(10);
        form->setHorizontalSpacing(16);
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    }

    this->fillNetworkForm_(network);
    this->fillStreamForm_(stream);
    left->setSpacing(16);
    left->addWidget(networkCard);
    left->addWidget(streamCard, 1); // both columns end on the same line

    this->fillAccessForm_(access);
    columns->setSpacing(16);
    columns->addLayout(left, 1);
    columns->addWidget(accessCard, 1);
    layout->addLayout(columns);
    this->_settingsSave = make_button("Save", "primary");
    QPushButton* reset = make_button("Revert", "ghost");
    save->addStretch();
    save->addWidget(reset);
    save->addWidget(this->_settingsSave);
    layout->addLayout(save);
    layout->addStretch();
    QObject::connect(this->_settingsSave, &QPushButton::clicked, this, &HostWindow::saveSettings_);
    QObject::connect(reset, &QPushButton::clicked, this, &HostWindow::loadSettings_);

    // One width for the short fields (numbers, lists): the values form a column
    for (QWidget* field: page->findChildren<QWidget*>())
        if (qobject_cast<QAbstractSpinBox*>(field) || qobject_cast<QComboBox*>(field)) field->setMinimumWidth(200);
    scroll->setWidget(page);
    this->_settingsScroll = scroll;
    this->_settingsColumns = columns;
    scroll->viewport()->installEventFilter(this);
    return scroll;
}

void xdesk::ui::gui::HostWindow::loadSettings_(void)
{
    const core::Settings& s = this->_host.config().settings();

    this->_setPort->setValue(s.port);
    this->_setBind->setText(s.bind);
    this->_setExposure->setCurrentIndex(std::max(0, this->_setExposure->findData(core::exposure_name(s.exposure))));
    this->_setPublicHost->setText(s.publicHost);
    this->_setDiscovery->setChecked(s.discovery);
    this->_setUdp->setChecked(s.udp);
    this->_setLanes->setChecked(s.lanes);
    this->_setCodeLength->setValue(s.codeLength);
    this->_setCodeLifetime->setValue(s.codeLifetime);
    this->_setApproval->setCurrentText(core::approval_name(s.approval));
    this->_setMaxSessions->setValue(s.maxSessions);
    this->_setMaxFailures->setValue(s.maxAuthFailures);
    this->_setIdle->setValue(s.idleTimeout);
    this->_setAllowControl->setChecked(s.allowControl);
    this->_setAllowTerminal->setChecked(s.allowTerminal);
    this->_setAllowClipboard->setChecked(s.allowClipboard);
    this->_setAllowWeb->setChecked(s.allowWeb);
    this->_setViewOnly->setChecked(s.viewOnlyDefault);
    this->_setBanOnTamper->setChecked(s.banOnTamper);
    this->_setFocusRequest->setChecked(s.focusRequest);
    this->_setFocusDelay->setValue(s.focusRequestDelay);
    this->_setShell->setText(s.shell);
    this->_setFps->setValue(s.fps);
    this->_setAutoResolution->setChecked(s.autoResolution);
    this->_setH264->setChecked(s.h264);
    this->_setHardwareVideo->setChecked(s.hardwareVideo);
    this->_setVideoCodec->setCurrentIndex(std::max(0, this->_setVideoCodec->findData(s.videoCodec)));
    this->_setResolution->setCurrentIndex(std::max(0, this->_setResolution->findData(s.maxHeight)));
    if (this->_setResolution->findData(s.maxHeight) < 0) {
        this->_setResolution->addItem(QString::number(s.maxHeight) + "p (config.json)", s.maxHeight);
        this->_setResolution->setCurrentIndex(this->_setResolution->count() - 1);
    }
    if (this->_setQuality->findData(s.quality) < 0) this->_setQuality->addItem("Custom - " + QString::number(s.quality) + " (config.json)", s.quality);
    this->_setQuality->setCurrentIndex(this->_setQuality->findData(s.quality));
    this->_setLanguage->setCurrentText(s.language);
    this->_setMinimized->setChecked(s.startMinimized);
}

void xdesk::ui::gui::HostWindow::saveSettings_(void)
{
    core::Settings s = this->_host.config().settings();

    s.port = static_cast<std::uint16_t>(this->_setPort->value());
    s.bind = this->_setBind->text().trimmed();
    s.exposure = core::exposure_from(this->_setExposure->currentData().toString());
    s.publicHost = this->_setPublicHost->text().trimmed();
    s.discovery = this->_setDiscovery->isChecked();
    s.udp = this->_setUdp->isChecked();
    s.lanes = this->_setLanes->isChecked();
    s.codeLength = this->_setCodeLength->value();
    s.codeLifetime = this->_setCodeLifetime->value();
    s.approval = core::approval_from(this->_setApproval->currentText());
    s.maxSessions = this->_setMaxSessions->value();
    s.maxAuthFailures = this->_setMaxFailures->value();
    s.idleTimeout = this->_setIdle->value();
    s.allowControl = this->_setAllowControl->isChecked();
    s.allowTerminal = this->_setAllowTerminal->isChecked();
    s.allowClipboard = this->_setAllowClipboard->isChecked();
    s.allowWeb = this->_setAllowWeb->isChecked();
    s.viewOnlyDefault = this->_setViewOnly->isChecked();
    s.banOnTamper = this->_setBanOnTamper->isChecked();
    s.focusRequest = this->_setFocusRequest->isChecked();
    s.focusRequestDelay = this->_setFocusDelay->value();
    s.shell = this->_setShell->text().trimmed();
    s.fps = this->_setFps->value();
    s.quality = this->_setQuality->currentData().toInt();
    s.maxHeight = this->_setResolution->currentData().toInt();
    s.autoResolution = this->_setAutoResolution->isChecked();
    s.h264 = this->_setH264->isChecked();
    s.hardwareVideo = this->_setHardwareVideo->isChecked();
    s.videoCodec = this->_setVideoCodec->currentData().toString();
    s.language = this->_setLanguage->currentText();
    s.startMinimized = this->_setMinimized->isChecked();
    try {
        if (!this->_host.applySettings(s)) {QMessageBox::warning(this, "Locked", "A remote session controls this PC: settings unchanged."); return;}
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Settings", QString("Could not apply the settings: ") + e.what());
        return;
    }
    QMessageBox::information(this, "Settings", "Settings saved.");
}
