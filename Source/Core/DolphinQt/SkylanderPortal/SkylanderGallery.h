// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QListWidget>

class SkylanderThumbnails;

// A list of figures which is shown as a grid of images. Items are expected to store the ID and
// variant of their figure as (id << 16 | var) in SkylanderGallery::IDS_ROLE.
class SkylanderGallery final : public QListWidget
{
  Q_OBJECT
public:
  static constexpr int IDS_ROLE = 1;

  static constexpr int MIN_THUMBNAIL_SIZE = 48;
  static constexpr int MAX_THUMBNAIL_SIZE = 256;
  static constexpr int DEFAULT_THUMBNAIL_SIZE = 96;

  explicit SkylanderGallery(QWidget* parent = nullptr);

  // The size is remembered across sessions
  int GetThumbnailSize() const { return m_thumbnail_size; }
  void SetThumbnailSize(int size);

  void OpenImageDirectory();
  void ExportImageFileNames();

protected:
  void showEvent(QShowEvent* event) override;

private:
  SkylanderThumbnails* m_thumbnails;
  int m_thumbnail_size;
};
