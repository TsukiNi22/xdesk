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
##  @file focus.cpp

File Description:
##  Host: panel focus and control given back to the local user
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/host/hub/Host.hpp"
#include <QDateTime>

void xdesk::host::Host::setPanelFocused(const bool focused)
{
    if (focused == this->_panelFocused) return;
    this->_panelFocused = focused;
    if (!focused) this->endFocus_(""); // every viewer controls again: nothing to ask
    if (focused && this->_focusOverride.isEmpty()) this->dropInput_();
    for (Session* s: this->_sessions)
        s->setControlPaused(focused && s->id() != this->_focusOverride);
    this->sendInputState_(); // the viewers show why their clicks do nothing meanwhile
}

void xdesk::host::Host::localPanelInput(void)
{
    Session* asking = this->_sessions.value(this->_focusRequest.isEmpty() ? this->_focusOverride : this->_focusRequest);

    if (this->_focusOverride.isEmpty() && this->_focusRequest.isEmpty()) return;
    if (asking) asking->sendJson({{"t", "info"}, {"text", "Someone uses the xdesk panel on the computer: the control is paused again"}});
    this->endFocus_("Someone uses the panel on this PC: the remote control is paused again");
    this->dropInput_();
    for (Session* s: this->_sessions)
        s->setControlPaused(this->_panelFocused);
    this->sendInputState_();
}

// The person at the computer comes first: keys up, a text being typed is dropped and its senders are told
void xdesk::host::Host::dropInput_(void)
{
    const bool typing = this->_injector && this->_injector->typing();

    if (this->_injector) this->_injector->releaseAll();
    if (!typing) return;
    for (Session* s: std::as_const(this->_sessions))
        if (s->mode() == "control") s->sendJson({{"t", "info"}, {"text", "The end of your text was not typed: the person at the computer took over"}});
}

void xdesk::host::Host::refuseFocusRequest(void)
{
    Session* s = this->_sessions.value(this->_focusRequest);

    if (this->_focusRequest.isEmpty()) return;
    if (s) s->sendJson({{"t", "info"}, {"text", "The person at the computer refused: the control stays paused"}});
    this->endFocus_("Request of the remote control refused locally");
    this->sendInputState_();
}

void xdesk::host::Host::requestFocus_(Session* session)
{
    const int delay = this->_config.settings().focusRequestDelay * 1000; // ms before the control is given back (setting)

    if (!this->_panelFocused || !session->permissions().control || session->mode() != "control" || this->_focusOverride == session->id()) {
        this->sendInputState_(session);
        return;
    }
    if (!this->_config.settings().focusRequest) {
        session->sendJson({{"t", "info"}, {"text", "This host does not let the viewers ask the control back: someone has to leave the xdesk panel on the computer"}});
        this->sendInputState_(session);
        return;
    }
    if (!this->_focusRequest.isEmpty()) {
        if (this->_focusRequest != session->id()) session->sendJson({{"t", "info"}, {"text", "Another viewer already asked the control back"}});
        this->sendInputState_(session);
        return;
    }
    this->_focusRequest = session->id();
    this->_focusDeadline = QDateTime::currentMSecsSinceEpoch() + delay;
    this->_focusTimer.start(delay);
    this->_log.warn("input", session->id(), session->name() + " asks the remote control back while the panel has the focus: given in " + QString::number(delay / 1000) + " s unless refused");
    this->sendInputState_(session);
    emit this->focusRequestChanged();
}

void xdesk::host::Host::grantFocus_(void)
{
    Session* s = this->_sessions.value(this->_focusRequest);

    this->_focusRequest.clear();
    this->_focusDeadline = 0;
    // Still connected, still controlling and the panel still focused: given back
    if (s && s->state() == State::Active && s->permissions().control && s->mode() == "control" && this->_panelFocused) {
        this->_focusOverride = s->id();
        s->setControlPaused(false);
        this->_log.alert("input", s->id(), "Remote control given back to " + s->name() + ": the panel kept the focus " + QString::number(this->_config.settings().focusRequestDelay) + " s (a key / click in the panel pauses it again)");
    }
    this->sendInputState_();
    emit this->focusRequestChanged();
}

void xdesk::host::Host::endFocus_(const QString& why)
{
    if (this->_focusRequest.isEmpty() && this->_focusOverride.isEmpty()) return;
    if (!why.isEmpty()) this->_log.info("input", this->_focusRequest.isEmpty() ? this->_focusOverride : this->_focusRequest, why);
    this->_focusTimer.stop();
    this->_focusRequest.clear();
    this->_focusOverride.clear();
    this->_focusDeadline = 0;
    emit this->focusRequestChanged();
}
