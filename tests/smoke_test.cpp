// Smoke test: pure logic that must work on any machine, without root and
// without a USB drive. Covers the hash helpers, the device-path naming and
// the invariants of the device enumeration.
//
// Exits 0 when every check passes, 1 otherwise.

#include "Hash.h"
#include "DeviceManager.h"
#include "TargetGuard.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QString>

#include <cstdio>

static int g_failures = 0;

static void check(bool condition, const QString &what) {
    const QByteArray label = what.toLocal8Bit();
    if (condition) {
        std::printf("ok   - %s\n", label.constData());
    } else {
        std::printf("FAIL - %s\n", label.constData());
        ++g_failures;
    }
}

static void checkHashes() {
    const QByteArray data("abc");

    check(Hash::toString(Hash::computeRaw(data, HashType::MD5))
              == QStringLiteral("900150983cd24fb0d6963f7d28e17f72"),
          QStringLiteral("MD5(\"abc\") matches the known vector"));
    check(Hash::toString(Hash::computeRaw(data, HashType::SHA1))
              == QStringLiteral("a9993e364706816aba3e25717850c26c9cd0d89d"),
          QStringLiteral("SHA-1(\"abc\") matches the known vector"));
    check(Hash::toString(Hash::computeRaw(data, HashType::SHA256))
              == QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
          QStringLiteral("SHA-256(\"abc\") matches the known vector"));
    check(Hash::toString(Hash::computeRaw(data, HashType::SHA512))
              == QStringLiteral("ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
                                "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"),
          QStringLiteral("SHA-512(\"abc\") matches the known vector"));

    // hashLength() feeds the validation of pasted checksums, so it must
    // agree with what toString() actually produces.
    const HashType types[] = {HashType::MD5, HashType::SHA1,
                              HashType::SHA256, HashType::SHA512};
    for (HashType type : types) {
        check(Hash::toString(Hash::computeRaw(data, type)).size()
                  == Hash::hashLength(type),
              QStringLiteral("%1 length agrees with hashLength()")
                  .arg(Hash::typeName(type)));
    }

    check(Hash::detectFromFileName(QStringLiteral("ubuntu-24.04.iso.sha256"))
              == HashType::SHA256,
          QStringLiteral("detectFromFileName() finds sha256"));
    check(Hash::detectFromFileName(QStringLiteral("foo.md5")) == HashType::MD5,
          QStringLiteral("detectFromFileName() finds md5"));
    check(Hash::detectFromFileName(QStringLiteral("foo.sha1")) == HashType::SHA1,
          QStringLiteral("detectFromFileName() finds sha1"));
    check(Hash::detectFromFileName(QStringLiteral("foo.sha512")) == HashType::SHA512,
          QStringLiteral("detectFromFileName() finds sha512"));
    check(Hash::detectFromFileName(QStringLiteral("checksums.txt")) == HashType::SHA256,
          QStringLiteral("detectFromFileName() defaults to sha256"));
}

static void checkFileHashing() {
    QTemporaryDir dir;
    if (!dir.isValid()) {
        check(false, QStringLiteral("temporary directory for file hashing"));
        return;
    }
    const QString path = dir.filePath(QStringLiteral("payload.bin"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        check(false, QStringLiteral("write temporary payload"));
        return;
    }
    file.write("abc");
    file.close();

    const QByteArray fromFile = Hash::compute(path, HashType::SHA256);
    check(fromFile == Hash::computeRaw("abc", HashType::SHA256),
          QStringLiteral("Hash::compute() hashes file contents"));
    check(Hash::verify(path, fromFile, HashType::SHA256),
          QStringLiteral("Hash::verify() accepts the matching checksum"));
    check(!Hash::verify(path, Hash::computeRaw("abd", HashType::SHA256),
                        HashType::SHA256),
          QStringLiteral("Hash::verify() rejects a different checksum"));
}

static void checkPartitionPaths() {
    DeviceInfo sda;
    sda.path = QStringLiteral("/dev/sda");
    check(sda.partitionPath(3) == QStringLiteral("/dev/sda3"),
          QStringLiteral("SATA partition path is /dev/sdaN"));

    DeviceInfo nvme;
    nvme.path = QStringLiteral("/dev/nvme0n1");
    check(nvme.partitionPath(1) == QStringLiteral("/dev/nvme0n1p1"),
          QStringLiteral("NVMe partition path is /dev/nvmeXnYpN"));

    DeviceInfo mmc;
    mmc.path = QStringLiteral("/dev/mmcblk0");
    check(mmc.partitionPath(2) == QStringLiteral("/dev/mmcblk0p2"),
          QStringLiteral("MMC partition path is /dev/mmcblkXpN"));
}

static void checkTargetGuard() {
    DeviceInfo drive;
    drive.path = QStringLiteral("/dev/sdz");
    drive.size = 8LL * 1024 * 1024 * 1024;
    drive.serial = QStringLiteral("0123456789ABCDEF");

    // A normal, removable, non-system device with root is accepted.
    check(TargetGuard::checkTarget(drive, true).isEmpty(),
          QStringLiteral("checkTarget() accepts a removable drive as root"));

    DeviceInfo system = drive;
    system.isSystem = true;
    check(TargetGuard::checkTarget(system, true).contains(QStringLiteral("system disk")),
          QStringLiteral("checkTarget() refuses the system disk"));

    DeviceInfo readonly = drive;
    readonly.isReadOnly = true;
    check(!TargetGuard::checkTarget(readonly, true).isEmpty(),
          QStringLiteral("checkTarget() refuses a read-only device"));

    check(!TargetGuard::checkTarget(drive, false).isEmpty(),
          QStringLiteral("checkTarget() refuses to write without root"));

    DeviceInfo empty;
    check(!TargetGuard::checkTarget(empty, true).isEmpty(),
          QStringLiteral("checkTarget() refuses an empty device path"));

    DeviceInfo traversal = drive;
    traversal.path = QStringLiteral("/dev/../etc/passwd");
    check(!TargetGuard::checkTarget(traversal, true).isEmpty(),
          QStringLiteral("checkTarget() refuses a non-/dev path"));

    DeviceInfo zeroSize = drive;
    zeroSize.size = 0;
    check(!TargetGuard::checkTarget(zeroSize, true).isEmpty(),
          QStringLiteral("checkTarget() refuses a zero-sized device"));

    // Identity: the device captured at selection time vs. a fresh probe.
    check(TargetGuard::checkIdentity(drive, drive).isEmpty(),
          QStringLiteral("checkIdentity() accepts an unchanged device"));

    DeviceInfo missing;
    check(TargetGuard::checkIdentity(drive, missing)
              .contains(QStringLiteral("no longer present")),
          QStringLiteral("checkIdentity() reports a detached device"));

    DeviceInfo resized = drive;
    resized.size = drive.size / 2;
    check(!TargetGuard::checkIdentity(drive, resized).isEmpty(),
          QStringLiteral("checkIdentity() reports a re-enumerated device"));

    DeviceInfo otherSerial = drive;
    otherSerial.serial = QStringLiteral("FEDCBA9876543210");
    check(!TargetGuard::checkIdentity(drive, otherSerial).isEmpty(),
          QStringLiteral("checkIdentity() reports a different serial"));

    DeviceInfo becameSystem = drive;
    becameSystem.isSystem = true;
    check(TargetGuard::checkIdentity(drive, becameSystem)
              .contains(QStringLiteral("system disk")),
          QStringLiteral("checkIdentity() catches a device that became the system disk"));
}

static void checkEnumeration() {
    // enumerate() must never hand back an entry the rest of the UI cannot
    // use: a real /dev path with a size. It must also not return loop
    // devices whose backing file is outside /tmp and the home directory.
    const QList<DeviceInfo> devices = DeviceManager::enumerate();
    const QString home = QDir::homePath();

    bool allUsable = true;
    for (const DeviceInfo &dev : devices) {
        if (!dev.path.startsWith(QStringLiteral("/dev/")) || dev.size <= 0)
            allUsable = false;
        if (dev.isLoop && !(dev.loopBackingFile.startsWith(QStringLiteral("/tmp/")) ||
                            dev.loopBackingFile.startsWith(home + QLatin1Char('/'))))
            allUsable = false;
    }
    check(allUsable, QStringLiteral("enumerate() returns only usable entries"));
    std::printf("     (%d device(s) enumerated)\n", int(devices.size()));
}

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);

    checkHashes();
    checkFileHashing();
    checkPartitionPaths();
    checkTargetGuard();
    checkEnumeration();

    if (g_failures == 0) {
        std::printf("\nall smoke checks passed\n");
        return 0;
    }
    std::printf("\n%d smoke check(s) failed\n", g_failures);
    return 1;
}
