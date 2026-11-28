#pragma once

#include <QString>

#include "DeviceManager.h"

// Defence in depth for the destructive write path.
//
// The UI and the CLI already refuse to select the system disk, but that
// check happens as long as it takes the user to pick a filesystem before
// the pipeline runs: the drive can be re-plugged, renumbered by the kernel
// (/dev/sdb becoming /dev/sdc), become read-only, or the process can end up
// without privileges in between. FormatWorker calls these functions again
// right before the first byte is written, so no destructive step depends on
// a check made minutes earlier.
//
// They are pure functions (no I/O) so the decision can be unit-tested
// without a real disk: the caller passes the device it captured when the
// operation was configured plus, for the identity check, a freshly
// enumerated one.
namespace TargetGuard {

// Empty string when `device` may be written to, otherwise the reason the
// operation must be aborted. Messages are English like the rest of the log.
inline QString checkTarget(const DeviceInfo &device, bool hasRoot) {
    if (device.path.isEmpty())
        return QStringLiteral("No target device was selected.");

    // Only a kernel block-device node is acceptable: a relative path or a
    // traversal such as /dev/../etc/passwd must never reach a write.
    if (!device.path.startsWith(QStringLiteral("/dev/")) ||
        device.path.contains(QStringLiteral("..")))
        return QStringLiteral("Invalid target device path: %1").arg(device.path);

    if (device.isSystem)
        return QStringLiteral(
            "Refusing to write to the system disk. The operation was aborted "
            "before touching %1.").arg(device.path);

    if (device.isReadOnly)
        return QStringLiteral("%1 is read-only.").arg(device.path);

    if (device.size <= 0)
        return QStringLiteral("%1 reports a size of 0 bytes.").arg(device.path);

    if (!hasRoot)
        return QStringLiteral(
            "Writing to a device requires administrator (root) privileges.");

    return QString();
}

// Compares the device captured when the operation was configured (`expected`)
// with a fresh enumeration of the same path (`current`).
inline QString checkIdentity(const DeviceInfo &expected,
                             const DeviceInfo &current) {
    if (current.path.isEmpty())
        return QStringLiteral("The target device %1 is no longer present.")
            .arg(expected.path);

    if (current.path != expected.path)
        return QStringLiteral("The target device changed from %1 to %2.")
            .arg(expected.path, current.path);

    if (!expected.serial.isEmpty() && !current.serial.isEmpty() &&
        expected.serial != current.serial)
        return QStringLiteral(
            "%1 is not the drive that was selected (serial %2, expected %3).")
            .arg(current.path, current.serial, expected.serial);

    if (expected.size > 0 && current.size > 0 && expected.size != current.size)
        return QStringLiteral(
            "%1 changed size since it was selected (%2 bytes, expected %3).")
            .arg(current.path).arg(current.size).arg(expected.size);

    // The device may have become the system disk between selection and write
    // (e.g. the user picked it while / was still on another drive).
    if (current.isSystem)
        return QStringLiteral(
            "Refusing to write to the system disk. The operation was aborted "
            "before touching %1.").arg(current.path);

    if (current.isReadOnly)
        return QStringLiteral("%1 became read-only.").arg(current.path);

    return QString();
}

} // namespace TargetGuard
