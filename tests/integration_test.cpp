// Integration test: attaches a file-backed loop device and checks that the
// application sees it as a removable target, then detaches it again.
//
// Requires root (losetup) and /dev/loop-control. When either is missing the
// test prints why and exits with 77, which CTest reports as SKIP
// (see SKIP_RETURN_CODE in tests/CMakeLists.txt). Nothing is written to
// the loop device, only attach/detach.
//
// Exits 0 on success, 1 on failure, 77 when it cannot run.

#include "DeviceManager.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <unistd.h>

#include <cstdio>

static constexpr qint64 kLoopSize = 16 * 1024 * 1024;
static constexpr int kSkip = 77;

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

static bool run(const QString &program, const QStringList &args,
                QString *output = nullptr) {
    QProcess p;
    p.start(program, args);
    if (!p.waitForFinished(30000) || p.exitStatus() != QProcess::NormalExit ||
        p.exitCode() != 0) {
        std::printf("     command failed: %s %s\n     %s\n",
                    qPrintable(program), qPrintable(args.join(QLatin1Char(' '))),
                    p.readAllStandardError().constData());
        return false;
    }
    if (output)
        *output = QString::fromLocal8Bit(p.readAllStandardOutput()).trimmed();
    return true;
}

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);

    if (geteuid() != 0) {
        std::printf("SKIP: the loop device test needs root (try sudo ctest)\n");
        return kSkip;
    }
    if (!QFileInfo::exists(QStringLiteral("/dev/loop-control"))) {
        std::printf("SKIP: /dev/loop-control is not available\n");
        return kSkip;
    }

    // enumerate() only surfaces loop devices whose backing file lives in
    // /tmp or the home directory, so create the image there.
    QTemporaryDir dir(QStringLiteral("/tmp/rufus-loop-test-XXXXXX"));
    if (!dir.isValid()) {
        std::printf("FAIL: cannot create a temporary directory in /tmp\n");
        return 1;
    }
    const QString imagePath = dir.filePath(QStringLiteral("virtual-usb.img"));

    QFile image(imagePath);
    if (!image.open(QIODevice::WriteOnly)) {
        std::printf("FAIL: cannot create %s\n", qPrintable(imagePath));
        return 1;
    }
    if (!image.resize(kLoopSize)) {
        std::printf("FAIL: cannot size %s to 16 MiB\n", qPrintable(imagePath));
        return 1;
    }
    image.close();

    QString loopPath;
    if (!run(QStringLiteral("losetup"),
             {QStringLiteral("--find"), QStringLiteral("--show"), imagePath},
             &loopPath) ||
        loopPath.isEmpty()) {
        std::printf("FAIL: losetup could not attach a loop device\n");
        return 1;
    }

    const bool attached = QFileInfo::exists(loopPath);

    // Everything from here on must detach the device on the way out.
    int result = 0;
    {
        check(attached, QStringLiteral("losetup attached %1").arg(loopPath));

        const QList<DeviceInfo> devices = DeviceManager::enumerate();
        const DeviceInfo dev = DeviceManager::getDevice(loopPath);

        check(!dev.path.isEmpty(),
              QStringLiteral("getDevice() finds the loop device"));
        check(dev.isLoop, QStringLiteral("the device is flagged as a loop device"));
        check(dev.size == kLoopSize,
              QStringLiteral("the reported size is 16 MiB (got %1)").arg(dev.size));
        check(dev.isSystem == false,
              QStringLiteral("the loop device is not flagged as the system disk"));
        check(dev.loopBackingFile == imagePath,
              QStringLiteral("the backing file is reported (%1)")
                  .arg(dev.loopBackingFile));

        bool listed = false;
        for (const DeviceInfo &d : devices) {
            if (d.path == loopPath)
                listed = true;
        }
        check(listed, QStringLiteral("enumerate() lists the virtual drive"));

        if (g_failures > 0)
            result = 1;
    }

    if (!run(QStringLiteral("losetup"),
             {QStringLiteral("--detach"), loopPath})) {
        std::printf("FAIL: losetup could not detach %s\n", qPrintable(loopPath));
        return 1;
    }

    const DeviceInfo afterDetach = DeviceManager::getDevice(loopPath);
    check(afterDetach.path.isEmpty(),
          QStringLiteral("the device is gone after detaching"));
    if (g_failures > 0)
        result = 1;

    if (result == 0)
        std::printf("\nall integration checks passed\n");
    else
        std::printf("\n%d integration check(s) failed\n", g_failures);
    return result;
}
