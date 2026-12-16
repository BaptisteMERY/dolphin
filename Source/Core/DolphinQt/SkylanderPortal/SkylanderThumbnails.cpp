// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "DolphinQt/SkylanderPortal/SkylanderThumbnails.h"

#include <algorithm>
#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QSaveFile>
#include <QStringList>
#include <QTextStream>

#include "Common/FileUtil.h"

#include "Core/IOS/USB/Emulated/Skylanders/Skylander.h"

// In KiB. This is enough for every figure at the default size, and for far more figures than fit on
// the screen at the maximum size.
constexpr int MAX_CACHE_SIZE = 128 * 1024;

// Copying many images at once causes many change notifications
constexpr int RESCAN_DELAY_MS = 500;

// Turns a name such as "Eruptor (LightCore)" into "eruptor_lightcore"
static QString NormalizeName(const QString& name)
{
  const QString decomposed = name.normalized(QString::NormalizationForm_KD).toLower();
  QString result;
  for (const QChar c : decomposed)
  {
    if ((c >= u'a' && c <= u'z') || (c >= u'0' && c <= u'9'))
      result += c;
    else if (c == u'\'' || c == u'’' || c.isMark())
      continue;
    else if (!result.isEmpty() && !result.endsWith(u'_'))
      result += u'_';
  }
  if (result.endsWith(u'_'))
    result.chop(1);
  return result;
}

// Figure names are intentionally not translated here, so that file names don't depend on the
// language Dolphin is set to.
static QString GetNameBasedFileName(const char* name)
{
  return NormalizeName(QString::fromUtf8(name));
}

// Uses decimal numbers, like the Customize dialog
static QString GetIDBasedFileName(u16 id, u16 var)
{
  return QStringLiteral("%1_%2").arg(id).arg(var);
}

SkylanderThumbnails::SkylanderThumbnails(QObject* parent) : QObject(parent), m_cache(MAX_CACHE_SIZE)
{
  m_rescan_timer.setSingleShot(true);
  m_rescan_timer.setInterval(RESCAN_DELAY_MS);
  connect(&m_rescan_timer, &QTimer::timeout, this, &SkylanderThumbnails::Rescan);
  connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_rescan_timer,
          qOverload<>(&QTimer::start));

  QDir().mkpath(GetDirectory());
  Rescan();
}

SkylanderThumbnails::~SkylanderThumbnails()
{
  m_thread_pool.clear();
  m_thread_pool.waitForDone();
}

QString SkylanderThumbnails::GetDirectory()
{
  return QString::fromStdString(File::GetUserPath(D_USER_IDX)) +
         QStringLiteral("Skylanders/Images/");
}

QPixmap SkylanderThumbnails::Get(u16 id, u16 var, int size)
{
  const u32 key = (u32{id} << 16) | var;
  const Thumbnail* const thumbnail = m_cache.object(key);
  const QPixmap pixmap = thumbnail ? thumbnail->pixmap : QPixmap();

  if ((!thumbnail || thumbnail->size != size) && !m_loading.contains(key))
  {
    const QString path = FindImage(id, var);
    if (!path.isEmpty())
      StartLoading(key, path, size);
  }

  return pixmap;
}

void SkylanderThumbnails::Rescan()
{
  const QString directory = GetDirectory();
  // The watch is lost if the directory gets deleted
  if (m_watcher.directories().isEmpty() && QFileInfo::exists(directory))
    m_watcher.addPath(directory);

  ++m_generation;
  m_thread_pool.clear();
  m_loading.clear();
  m_cache.clear();
  m_files.clear();

  // Which formats other than PNG are supported depends on the available Qt plugins
  QStringList filters;
  for (const QByteArray& format : QImageReader::supportedImageFormats())
    filters << QStringLiteral("*.") + QString::fromLatin1(format);

  for (const QFileInfo& file : QDir(directory).entryInfoList(filters, QDir::Files, QDir::Name))
  {
    const QString name = NormalizeName(file.completeBaseName());
    if (!m_files.contains(name))
      m_files.insert(name, file.filePath());
  }

  emit Changed();
}

bool SkylanderThumbnails::ExportFileNames(const QString& path) const
{
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    return false;

  QTextStream stream(&file);
  stream << "Name,File name,Alternative file name,Image found\n";
  for (const auto& [ids, data] : IOS::HLE::USB::list_skylanders)
  {
    // None of the names contain quotation marks, so there is no need to escape them
    stream << '"' << data.name << "\"," << GetNameBasedFileName(data.name) << ".png,"
           << GetIDBasedFileName(ids.first, ids.second) << ".png,"
           << (FindImage(ids.first, ids.second).isEmpty() ? "no" : "yes") << '\n';
  }
  stream.flush();

  return file.commit();
}

QString SkylanderThumbnails::FindImage(u16 id, u16 var) const
{
  const auto skylander = IOS::HLE::USB::list_skylanders.find(std::make_pair(id, var));
  if (skylander != IOS::HLE::USB::list_skylanders.end())
  {
    const auto file = m_files.constFind(GetNameBasedFileName(skylander->second.name));
    if (file != m_files.constEnd())
      return *file;
  }

  return m_files.value(GetIDBasedFileName(id, var));
}

void SkylanderThumbnails::StartLoading(u32 key, const QString& path, int size)
{
  m_loading.insert(key);
  m_thread_pool.start([this, key, path, size, generation = m_generation] {
    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);

    // Let the decoder downscale if it can, since this is a lot faster for large images
    const QSize full_size = reader.size();
    if (full_size.width() > size || full_size.height() > size)
      reader.setScaledSize(full_size.scaled(size, size, Qt::KeepAspectRatio));

    QImage image = reader.read();
    if (image.width() > size || image.height() > size)
      image = image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QMetaObject::invokeMethod(
        this, [this, key, size, generation, image] { OnLoaded(key, size, generation, image); },
        Qt::QueuedConnection);
  });
}

void SkylanderThumbnails::OnLoaded(u32 key, int size, u32 generation, const QImage& image)
{
  if (generation != m_generation)
    return;

  m_loading.remove(key);
  // Images which failed to load are cached as null pixmaps to avoid trying to load them repeatedly
  const int cost = std::max<int>(1, static_cast<int>(image.sizeInBytes() / 1024));
  m_cache.insert(key, new Thumbnail{QPixmap::fromImage(image), size}, cost);
  emit Changed();
}
