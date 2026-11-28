// Smoke test: pure logic that must work on any machine, without root and
// without a USB drive. Covers the hash helpers, the device-path naming and
// the invariants of the device enumeration.
//
// Exits 0 when every check passes, 1 otherwise.

#include "Hash.h"
#include "DeviceManager.h"
#include "PartitionManager.h"
#include "ImageHandler.h"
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

// String parsing used by the CLI (--boot / --filesystem) and by the saved
// settings: a silent fallback here writes a different file system than the
// one the user asked for, so the mapping is pinned.
static void checkStringMappings() {
    check(PartitionManager::fsFromString(QStringLiteral("FAT32")) == FileSystem::FAT32,
          QStringLiteral("fsFromString() reads FAT32"));
    check(PartitionManager::fsFromString(QStringLiteral("fat32")) == FileSystem::FAT32,
          QStringLiteral("fsFromString() is case-insensitive"));
    check(PartitionManager::fsFromString(QStringLiteral("NTFS")) == FileSystem::NTFS,
          QStringLiteral("fsFromString() reads NTFS"));
    check(PartitionManager::fsFromString(QStringLiteral("ext4")) == FileSystem::ext4,
          QStringLiteral("fsFromString() reads ext4"));
    check(PartitionManager::fsFromString(QStringLiteral("exfat")) == FileSystem::exFAT,
          QStringLiteral("fsFromString() reads exFAT"));
    check(PartitionManager::fsFromString(QStringLiteral("nonsense")) == FileSystem::FAT32,
          QStringLiteral("fsFromString() falls back to FAT32"));

    check(PartitionManager::schemeFromString(QStringLiteral("gpt")) == PartitionScheme::GPT,
          QStringLiteral("schemeFromString() reads gpt"));
    check(PartitionManager::schemeFromString(QStringLiteral("MBR")) == PartitionScheme::MBR,
          QStringLiteral("schemeFromString() reads MBR"));
    check(PartitionManager::schemeFromString(QStringLiteral("mbr_for_uefi")) ==
              PartitionScheme::MBRForUEFI,
          QStringLiteral("schemeFromString() reads MBR for UEFI"));
    check(PartitionManager::schemeFromString(QStringLiteral("nonsense")) ==
              PartitionScheme::MBR,
          QStringLiteral("schemeFromString() falls back to MBR"));
}

static void checkExtensionMapping() {
    check(ImageHandler::detectByExtension(QStringLiteral("ubuntu.iso")) == ImageType::ISO,
          QStringLiteral("detectByExtension() maps .iso"));
    check(ImageHandler::detectByExtension(QStringLiteral("IMAGE.ISO")) == ImageType::ISO,
          QStringLiteral("detectByExtension() ignores the case"));
    check(ImageHandler::detectByExtension(QStringLiteral("disk.img")) == ImageType::IMG,
          QStringLiteral("detectByExtension() maps .img"));
    check(ImageHandler::detectByExtension(QStringLiteral("disk.img.gz")) ==
              ImageType::CompressedGz,
          QStringLiteral("detectByExtension() maps .gz"));
    check(ImageHandler::detectByExtension(QStringLiteral("disk.vhdx")) == ImageType::VHDX,
          QStringLiteral("detectByExtension() maps .vhdx"));
    check(ImageHandler::detectByExtension(QStringLiteral("install.wim")) == ImageType::WIM,
          QStringLiteral("detectByExtension() maps .wim"));
    check(ImageHandler::detectByExtension(QStringLiteral("notes.txt")) ==
              ImageType::Unknown,
          QStringLiteral("detectByExtension() leaves unknown extensions unknown"));
}

// Cluster sizes are computed from the drive size; an empty mask or a zero
// default would make the combo box offer nothing (or the wrong size).
static void checkClusterSizes() {
    const ClusterSizeInfo fat32Small =
        PartitionManager::getClusterSizes(FileSystem::FAT32, 64LL * 1024 * 1024);
    check(fat32Small.allowedMask != 0 && fat32Small.defaultSize > 0,
          QStringLiteral("FAT32 on a 64 MiB drive offers cluster sizes"));

    const ClusterSizeInfo fat32Tiny =
        PartitionManager::getClusterSizes(FileSystem::FAT32, 16LL * 1024 * 1024);
    check(fat32Tiny.allowedMask == 0 && fat32Tiny.defaultSize == 0,
          QStringLiteral("FAT32 offers nothing below 32 MiB"));

    const ClusterSizeInfo fat32Large =
        PartitionManager::getClusterSizes(FileSystem::FAT32, 64LL * 1024 * 1024 * 1024);
    check(fat32Large.defaultSize == 32 * 1024,
          QStringLiteral("FAT32 on a 64 GiB drive defaults to 32 KiB clusters"));

    const ClusterSizeInfo ntfs =
        PartitionManager::getClusterSizes(FileSystem::NTFS, 64LL * 1024 * 1024 * 1024);
    check(ntfs.defaultSize > 0 && (ntfs.allowedMask != 0),
          QStringLiteral("NTFS on a 64 GiB drive offers cluster sizes"));

    const ClusterSizeInfo fat16 =
        PartitionManager::getClusterSizes(FileSystem::FAT16, 2LL * 1024 * 1024 * 1024);
    check(fat16.defaultSize > 0,
          QStringLiteral("FAT16 on a 2 GiB drive has a default cluster size"));
}

// Only file systems the bootloader can actually boot from may be offered.
static void checkAllowedFileSystems() {
    const QList<FileSystem> uefiNtfs = PartitionManager::getAllowedFileSystems(
        BootType::UefiNtfs, QString(), false);
    check(uefiNtfs.contains(FileSystem::NTFS), 
          QStringLiteral("UEFI:NTFS allows NTFS"));
    check(!uefiNtfs.contains(FileSystem::FAT32),
          QStringLiteral("UEFI:NTFS does not offer FAT32"));

    const QList<FileSystem> reactos = PartitionManager::getAllowedFileSystems(
        BootType::ReactOS, QString(), false);
    check(reactos.contains(FileSystem::FAT32),
          QStringLiteral("ReactOS allows FAT32"));
    check(!reactos.contains(FileSystem::ext4),
          QStringLiteral("ReactOS does not offer ext4"));

    const QList<FileSystem> grub2 = PartitionManager::getAllowedFileSystems(
        BootType::Grub2, QString(), false);
    check(grub2.contains(FileSystem::ext4) && grub2.contains(FileSystem::NTFS),
          QStringLiteral("GRUB2 allows ext4 and NTFS"));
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
    check(TargetGuard::isEmpty(TargetGuard::checkIdentity(drive, drive)),
          QStringLiteral("checkIdentity() accepts an unchanged device"));

    DeviceInfo missing;
    check(TargetGuard::checkIdentity(drive, missing)
              .refusal.contains(QStringLiteral("no longer present")),
          QStringLiteral("checkIdentity() refuses a detached device"));

    // A different size or serial is a warning, never a refusal: the fresh
    // enumeration can disagree with the earlier one for the same drive, and
    // aborting there would block a write the user already confirmed.
    DeviceInfo resized = drive;
    resized.size = drive.size / 2;
    const TargetGuard::IdentityReport resizedReport =
        TargetGuard::checkIdentity(drive, resized);
    check(resizedReport.refusal.isEmpty(),
          QStringLiteral("checkIdentity() does not refuse a size difference"));
    check(resizedReport.warnings.size() == 1 &&
              resizedReport.warnings.first().contains(QStringLiteral("now reports")),
          QStringLiteral("checkIdentity() warns about a size difference"));

    DeviceInfo otherSerial = drive;
    otherSerial.serial = QStringLiteral("FEDCBA9876543210");
    const TargetGuard::IdentityReport serialReport =
        TargetGuard::checkIdentity(drive, otherSerial);
    check(serialReport.refusal.isEmpty(),
          QStringLiteral("checkIdentity() does not refuse a serial difference"));
    check(serialReport.warnings.size() == 1 &&
              serialReport.warnings.first().contains(QStringLiteral("reports serial")),
          QStringLiteral("checkIdentity() warns about a serial difference"));

    // "Unknown" is not "changed": a probe that omits the serial or reports
    // no size must not produce a warning out of thin air.
    DeviceInfo unknown;
    unknown.path = drive.path;
    check(TargetGuard::isEmpty(TargetGuard::checkIdentity(drive, unknown)),
          QStringLiteral("checkIdentity() ignores unknown size and serial values"));

    DeviceInfo becameSystem = drive;
    becameSystem.isSystem = true;
    check(TargetGuard::checkIdentity(drive, becameSystem)
              .refusal.contains(QStringLiteral("system disk")),
          QStringLiteral("checkIdentity() catches a device that became the system disk"));

    DeviceInfo becameReadOnly = drive;
    becameReadOnly.isReadOnly = true;
    check(!TargetGuard::checkIdentity(drive, becameReadOnly).refusal.isEmpty(),
          QStringLiteral("checkIdentity() refuses a device that became read-only"));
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
    checkStringMappings();
    checkExtensionMapping();
    checkClusterSizes();
    checkAllowedFileSystems();
    checkTargetGuard();
    checkEnumeration();

    if (g_failures == 0) {
        std::printf("\nall smoke checks passed\n");
        return 0;
    }
    std::printf("\n%d smoke check(s) failed\n", g_failures);
    return 1;
}
