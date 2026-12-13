#pragma once
#include <QIcon>

namespace Launcher::Multiplayer
{
    // Use the original OpenMW launcher resource for application/window icons.
    // The dedicated server has a separately badged Windows resource.
    inline QIcon omwmpIcon()
    {
        return QIcon(QStringLiteral(":/images/openmw.png"));
    }
}
