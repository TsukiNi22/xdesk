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
##  @file fields.cpp

File Description:
##  Rows of the settings page of the host terminal panel
\**************************************************************/

#include "xdesk/ui/tty/host/SettingFields.hpp"
#include "xdesk/core/Config.hpp"

const QList<xdesk::ui::tty::SettingField>& xdesk::ui::tty::settings_fields(void)
{
    using S = xdesk::core::Settings;
    static const QList<SettingField> FIELDS = {
        {"Network", "Port", FieldKind::Number, 1, 65535, 1, "", {}, [](const S& s) {return QVariant(s.port);}, [](S& s, const QVariant& v) {s.port = static_cast<std::uint16_t>(v.toInt());}},
        {"Network", "Listen on", FieldKind::Text, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.bind);}, [](S& s, const QVariant& v) {s.bind = v.toString().trimmed();}},
        {"Network", "Exposure", FieldKind::Choice, 0, 0, 0, "", {{"LAN only", "lan"}, {"LAN + Tailscale", "tailscale"}, {"LAN + internet (UPnP router port)", "upnp"}, {"LAN + internet (bore.pub tunnel)", "bore"}, {"LAN + internet (Cloudflare tunnel)", "cloudflared"}, {"LAN + internet (ngrok tunnel)", "ngrok"}, {"LAN + internet (port forwarded by hand)", "manual"}},
            [](const S& s) {return QVariant(xdesk::core::exposure_name(s.exposure));}, [](S& s, const QVariant& v) {s.exposure = xdesk::core::exposure_from(v.toString());}},
        {"Network", "Public address", FieldKind::Text, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.publicHost);}, [](S& s, const QVariant& v) {s.publicHost = v.toString().trimmed();}},
        {"Network", "Announce on the LAN", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.discovery);}, [](S& s, const QVariant& v) {s.discovery = v.toBool();}},
        {"Network", "Video over UDP (native, app)", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.udp);}, [](S& s, const QVariant& v) {s.udp = v.toBool();}},
        {"Network", "Extra sockets (web viewers)", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.lanes);}, [](S& s, const QVariant& v) {s.lanes = v.toBool();}},
        {"Stream", "Max FPS", FieldKind::Number, 1, 120, 5, " fps", {}, [](const S& s) {return QVariant(s.fps);}, [](S& s, const QVariant& v) {s.fps = v.toInt();}},
        {"Stream", "Resolution", FieldKind::Choice, 0, 0, 0, "", {{"Screen size (native)", 0}, {"1440p", 1440}, {"1080p - Full HD", 1080}, {"720p - HD", 720}, {"480p", 480}, {"360p", 360}, {"240p", 240}, {"144p", 144}},
            [](const S& s) {return QVariant(s.maxHeight);}, [](S& s, const QVariant& v) {s.maxHeight = v.toInt();}},
        {"Stream", "Automatic resolution (slow links)", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.autoResolution);}, [](S& s, const QVariant& v) {s.autoResolution = v.toBool();}},
        {"Stream", "Video for far viewers", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.h264);}, [](S& s, const QVariant& v) {s.h264 = v.toBool();}},
        {"Stream", "Encode the video on the GPU (FFmpeg 8)", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.hardwareVideo);}, [](S& s, const QVariant& v) {s.hardwareVideo = v.toBool();}},
        {"Stream", "Video codec", FieldKind::Choice, 0, 0, 0, "", {{"Automatic (AV1, HEVC, then H.264)", "auto"}, {"H.264 first", "h264"}, {"HEVC first", "hevc"}, {"AV1 first", "av1"}}, [](const S& s) {return QVariant(s.videoCodec);}, [](S& s, const QVariant& v) {s.videoCodec = v.toString();}},
        {"Stream", "Image quality", FieldKind::Choice, 0, 0, 0, "", {{"Low - 40", 40}, {"Medium - 55", 55}, {"High - 70 (default)", 70}, {"Very high - 85", 85}, {"Maximum - 100", 100}},
            [](const S& s) {return QVariant(s.quality);}, [](S& s, const QVariant& v) {s.quality = v.toInt();}},
        {"Stream", "Language", FieldKind::Choice, 0, 0, 0, "", {{"en", "en"}, {"fr", "fr"}}, [](const S& s) {return QVariant(s.language);}, [](S& s, const QVariant& v) {s.language = v.toString();}},
        {"Stream", "Start in the tray (gui)", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.startMinimized);}, [](S& s, const QVariant& v) {s.startMinimized = v.toBool();}},
        {"Access & security", "Code length", FieldKind::Number, 6, 24, 1, "", {}, [](const S& s) {return QVariant(s.codeLength);}, [](S& s, const QVariant& v) {s.codeLength = v.toInt();}},
        {"Access & security", "Code lifetime", FieldKind::Number, 0, 86400, 60, " s", {}, [](const S& s) {return QVariant(s.codeLifetime);}, [](S& s, const QVariant& v) {s.codeLifetime = v.toInt();}},
        {"Access & security", "Ask before accepting", FieldKind::Choice, 0, 0, 0, "", {{"untrusted", "untrusted"}, {"always", "always"}, {"never", "never"}},
            [](const S& s) {return QVariant(xdesk::core::approval_name(s.approval));}, [](S& s, const QVariant& v) {s.approval = xdesk::core::approval_from(v.toString());}},
        {"Access & security", "Max sessions", FieldKind::Number, 1, 64, 1, "", {}, [](const S& s) {return QVariant(s.maxSessions);}, [](S& s, const QVariant& v) {s.maxSessions = v.toInt();}},
        {"Access & security", "Failures before ban", FieldKind::Number, 1, 100, 1, "", {}, [](const S& s) {return QVariant(s.maxAuthFailures);}, [](S& s, const QVariant& v) {s.maxAuthFailures = v.toInt();}},
        {"Access & security", "Idle kick", FieldKind::Number, 0, 86400, 60, " s", {}, [](const S& s) {return QVariant(s.idleTimeout);}, [](S& s, const QVariant& v) {s.idleTimeout = v.toInt();}},
        {"Access & security", "Allow keyboard & mouse control", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.allowControl);}, [](S& s, const QVariant& v) {s.allowControl = v.toBool();}},
        {"Access & security", "Allow remote terminals", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.allowTerminal);}, [](S& s, const QVariant& v) {s.allowTerminal = v.toBool();}},
        {"Access & security", "Allow the shared clipboard", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.allowClipboard);}, [](S& s, const QVariant& v) {s.allowClipboard = v.toBool();}},
        {"Access & security", "Allow browsers and the android app", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.allowWeb);}, [](S& s, const QVariant& v) {s.allowWeb = v.toBool();}},
        {"Access & security", "New sessions start view only", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.viewOnlyDefault);}, [](S& s, const QVariant& v) {s.viewOnlyDefault = v.toBool();}},
        {"Access & security", "Automatic bans (tamper, unclean stop, wrong codes)", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.banOnTamper);}, [](S& s, const QVariant& v) {s.banOnTamper = v.toBool();}},
        {"Access & security", "Viewers may ask the control back", FieldKind::Toggle, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.focusRequest);}, [](S& s, const QVariant& v) {s.focusRequest = v.toBool();}},
        {"Access & security", "Control given back after", FieldKind::Number, 5, 3600, 5, " s", {}, [](const S& s) {return QVariant(s.focusRequestDelay);}, [](S& s, const QVariant& v) {s.focusRequestDelay = v.toInt();}},
        {"Access & security", "Terminal shell", FieldKind::Text, 0, 0, 0, "", {}, [](const S& s) {return QVariant(s.shell);}, [](S& s, const QVariant& v) {s.shell = v.toString().trimmed();}},
    };

    return FIELDS;
}

// Text of a setting value
QString xdesk::ui::tty::field_value(const SettingField& field, const xdesk::core::Settings& settings)
{
    const QVariant value = field.get(settings);

    switch (field.kind) {
        case FieldKind::Toggle: return value.toBool() ? "● on" : "○ off";
        case FieldKind::Number: return "◂ " + QString::number(value.toInt()) + field.suffix + " ▸";
        case FieldKind::Text:   return value.toString();
        case FieldKind::Choice:
            for (const QPair<QString, QVariant>& choice: field.choices)
                if (choice.second == value) return "◂ " + choice.first + " ▸";
            return "◂ " + value.toString() + " (config.json) ▸";
    }
    return "";
}
