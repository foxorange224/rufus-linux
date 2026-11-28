#pragma once

#include <QString>
#include <QStringList>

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

// Result of re-probing a device that was selected earlier.
//
// Only differences that make the write unsafe are refusals. Size and serial
// are warnings on purpose: the enumeration reads them from sysfs and from
// the USB descriptors, and a fresh probe can report a slightly different
// size (removable media reporting its slot size instead of the medium, a
// card reader that reports 0 until a card is inserted) or no serial at all
// (some UAS/USB bridges omit it) for the very same drive. Aborting on those
// would refuse a perfectly valid write the user already confirmed, so they
// are logged and the operation continues.
struct IdentityReport {
    QString refusal;         // non-empty: the write must not start
    QStringList warnings;    // non-fatal differences, logged by the caller
};

inline bool isEmpty(const IdentityReport &report) {
    return report.refusal.isEmpty() && report.warnings.isEmpty();
}

// Compares the device captured when the operation was configured (`expected`)
// with a fresh enumeration of the same path (`current`).
inline IdentityReport checkIdentity(const DeviceInfo &expected,
                                    const DeviceInfo &current) {
    IdentityReport report;

    // A device that is not there any more is a hard failure: there is no
    // longer any node to write to, and the operation would otherwise go on
    // to recreate partitions on a path the kernel has already reused.
    if (current.path.isEmpty()) {
        report.refusal = QStringLiteral("The target device %1 is no longer present.")
            .arg(expected.path);
        return report;
    }

    if (current.path != expected.path) {
        report.refusal = QStringLiteral("The target device changed from %1 to %2.")
            .arg(expected.path, current.path);
        return report;
    }

    // Both sides have to know the value to disagree about it: an empty
    // serial or a 0 size from the fresh probe means "unknown", not "changed".
    if (!expected.serial.isEmpty() && !current.serial.isEmpty() &&
        expected.serial != current.serial) {
        report.warnings.append(
            QStringLiteral("%1 reports serial %2, but it was selected with %3. "
                           "Continuing, but make sure this is the intended drive.")
                .arg(current.path, current.serial, expected.serial));
    }

    if (expected.size > 0 && current.size > 0 && expected.size != current.size) {
        report.warnings.append(
            QStringLiteral("%1 now reports %2 bytes instead of %3. "
                           "Continuing with the freshly enumerated size.")
                .arg(current.path).arg(current.size).arg(expected.size));
    }

    // The device may have become the system disk between selection and write
    // (e.g. the user picked it while / was still on another drive).
    if (current.isSystem) {
        report.refusal = QStringLiteral(
            "Refusing to write to the system disk. The operation was aborted "
            "before touching %1.").arg(current.path);
        return report;
    }

    if (current.isReadOnly) {
        report.refusal = QStringLiteral("%1 became read-only.").arg(current.path);
        return report;
    }

    return report;
}

} // namespace TargetGuard
