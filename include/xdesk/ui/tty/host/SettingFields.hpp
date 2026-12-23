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
##  @file SettingFields.hpp

File Description:
##  Rows of the settings page of the host terminal panel
\**************************************************************/

#ifndef SETTINGFIELDS_H
    #define SETTINGFIELDS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    #include "../../../core/Config.hpp" // xdesk::core::Settings
    #define _Attribute
    #include <utils/utils.hpp>          // _nodiscard
    #include <functional>               // std::function
    #include <QVariant>                 // QVariant
    #include <QString>                  // QString
    #include <QList>                    // QList
    #include <QPair>                    // QPair

namespace xdesk::ui::tty { // namespace start

//----------------------------------------------------------------//
/* ENUM */

enum class FieldKind {
    Number,
    Text,
    Toggle,
    Choice,
};

//----------------------------------------------------------------//
/* STRUCT */

// One row of the settings page
struct SettingField {
    QString section;
    QString label;
    FieldKind kind = FieldKind::Number;
    int min = 0;
    int max = 0;
    int step = 1;
    QString suffix = "";
    QList<QPair<QString, QVariant>> choices; // <label, value>
    std::function<QVariant(const core::Settings&)> get;
    std::function<void(core::Settings&, const QVariant&)> set;
};

//----------------------------------------------------------------//
/* PROTOTYPE */

// Every row of the settings page, in order
_nodiscard const QList<SettingField>& settings_fields(void);
// Text of a setting value
_nodiscard QString field_value(const SettingField& field, const core::Settings& settings);

} // namespace end
#endif /* SETTINGFIELDS_H */
