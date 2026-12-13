#include "core/Displays.h"

#include <QMap>
#include <tuple>
#include <vector>
#include <windows.h>

QList<QStringList> Displays::duplicated() {
    UINT32 pathCount = 0, modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) return {};
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) !=
        ERROR_SUCCESS)
        return {};
    // Monitors fed from the same source show the same picture.
    QMap<std::tuple<quint32, qint32, quint32>, QStringList> sources;
    for (UINT32 i = 0; i < pathCount; ++i) {
        const auto& path = paths[i];
        DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
        name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        name.header.size = sizeof name;
        name.header.adapterId = path.targetInfo.adapterId;
        name.header.id = path.targetInfo.id;
        QString monitor;
        if (DisplayConfigGetDeviceInfo(&name.header) == ERROR_SUCCESS)
            monitor = QString::fromWCharArray(name.monitorFriendlyDeviceName);
        const auto& source = path.sourceInfo;
        sources[{source.adapterId.LowPart, source.adapterId.HighPart, source.id}]
            << (monitor.isEmpty() ? QStringLiteral("Monitor %1").arg(i + 1) : monitor);
    }
    QList<QStringList> groups;
    for (const QStringList& shown : std::as_const(sources))
        if (shown.size() > 1) groups << shown;
    return groups;
}

bool Displays::extend() {
    return SetDisplayConfig(0, nullptr, 0, nullptr, SDC_APPLY | SDC_TOPOLOGY_EXTEND) == ERROR_SUCCESS;
}
