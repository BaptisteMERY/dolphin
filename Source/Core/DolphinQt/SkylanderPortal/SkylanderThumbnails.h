// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QCache>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QString>
#include <QThreadPool>
#include <QTimer>

#include "Common/CommonTypes.h"

class QImage;

// Provides downscaled versions of the optional, user-supplied figure images. Images are decoded on
// worker threads and kept in memory at the size they are displayed at.
class SkylanderThumbnails final : public QObject
{
  Q_OBJECT
public:
  explicit SkylanderThumbnails(QObject* parent = nullptr);
  ~SkylanderThumbnails() override;

  // The directory users can put their images in, with a trailing slash.
  static QString GetDirectory();

  // Returns the image of a figure, fitted into a square of the given size in device pixels. Returns
  // a null pixmap if there is no image or if it is still loading, in which case Changed is emitted
  // once it is available. While switching sizes, the previous size is returned in the meantime.
  QPixmap Get(u16 id, u16 var, int size);

  // Forgets all loaded images and looks for image files again.
  void Rescan();

  // Writes a CSV file which lists the image file name of every known figure.
  bool ExportFileNames(const QString& path) const;

signals:
  void Changed();

private:
  struct Thumbnail
  {
    QPixmap pixmap;
    int size;
  };

  QString FindImage(u16 id, u16 var) const;
  void StartLoading(u32 key, const QString& path, int size);
  void OnLoaded(u32 key, int size, u32 generation, const QImage& image);

  // Maps normalized file names without extension to file paths
  QHash<QString, QString> m_files;
  QCache<u32, Thumbnail> m_cache;
  QSet<u32> m_loading;
  // Incremented on every rescan so that results of outdated loads can be ignored
  u32 m_generation = 0;

  QFileSystemWatcher m_watcher;
  QTimer m_rescan_timer;
  QThreadPool m_thread_pool;
};
