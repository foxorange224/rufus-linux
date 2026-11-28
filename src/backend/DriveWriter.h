#pragma once

#include <QString>
#include <functional>

struct WriteResult {
    bool success = false;
    bool cancelled = false;
    qint64 bytesWritten = 0;
    qint64 totalBytes = 0;
    int errors = 0;
    double elapsedSeconds = 0.0;
    QString errorMessage;
};

class DriveWriter {
public:
    static WriteResult writeImage(const QString &imagePath, const QString &devicePath,
                                  bool isCompressed = false,
                                  std::function<void(qint64)> progressCallback = nullptr,
                                  std::function<bool()> isCancelled = nullptr);
    static WriteResult writeDD(const QString &imagePath, const QString &devicePath,
                               std::function<void(qint64)> progressCallback = nullptr,
                               std::function<bool()> isCancelled = nullptr);
    static WriteResult writeZeros(const QString &devicePath, qint64 numBytes = 0,
                                  std::function<void(qint64)> progressCallback = nullptr,
                                  std::function<bool()> isCancelled = nullptr);
    // Zero `numBytes` starting at `offset` (used to clear the GPT backup
    // header at the end of the drive without an external dd).
    static WriteResult writeZerosAt(const QString &devicePath, qint64 offset,
                                    qint64 numBytes);
    // Copy a file onto the device starting at `offset`, at most `maxBytes`
    // (0 = whole file). Used for MBR/VBR boot code, which is a few hundred
    // bytes at a fixed sector and must not have its own code path.
    static WriteResult writeFileAt(const QString &filePath,
                                   const QString &devicePath, qint64 offset,
                                   qint64 maxBytes = 0);
    static WriteResult writeSparse(const QString &imagePath, const QString &devicePath,
                                   std::function<void(qint64)> progressCallback = nullptr);

    static bool syncDevice(const QString &devicePath);

private:
    static int openDeviceRaw(const QString &path, bool write = true);
    static bool isSectorAligned(qint64 offset, int sectorSize);
};
