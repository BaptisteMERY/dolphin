// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "DolphinQt/SkylanderPortal/SkylanderGallery.h"

#include <algorithm>
#include <utility>

#include <QColor>
#include <QDesktopServices>
#include <QDir>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>
#include <QSettings>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QTextOption>
#include <QToolTip>
#include <QUrl>

#include "Common/CommonTypes.h"

#include "Core/IOS/USB/Emulated/Skylanders/Skylander.h"

#include "DolphinQt/Settings.h"
#include "DolphinQt/SkylanderPortal/SkylanderThumbnails.h"

static const QString THUMBNAIL_SIZE_KEY = QStringLiteral("skylanderportal/thumbnailsize");

constexpr int TILE_PADDING = 6;
constexpr int ELEMENT_BAND_HEIGHT = 5;
constexpr int MAX_NAME_LINES = 3;

static QColor GetElementColor(u16 id, u16 var)
{
  using IOS::HLE::USB::Element;

  const auto skylander = IOS::HLE::USB::list_skylanders.find(std::make_pair(id, var));
  if (skylander == IOS::HLE::USB::list_skylanders.end())
    return QColor(128, 128, 128);

  switch (skylander->second.element)
  {
  case Element::Magic:
    return QColor(142, 68, 190);
  case Element::Fire:
    return QColor(224, 72, 32);
  case Element::Air:
    return QColor(120, 200, 235);
  case Element::Life:
    return QColor(84, 168, 52);
  case Element::Undead:
    return QColor(96, 100, 124);
  case Element::Earth:
    return QColor(150, 98, 48);
  case Element::Water:
    return QColor(36, 108, 208);
  case Element::Tech:
    return QColor(236, 150, 28);
  case Element::Dark:
    return QColor(52, 44, 72);
  case Element::Light:
    return QColor(246, 222, 120);
  case Element::Other:
  default:
    return QColor(128, 128, 128);
  }
}

static QString GetInitials(const QString& name)
{
  // Ignore the variant, which is in parentheses
  const QStringList words =
      name.section(u'(', 0, 0)
          .split(QRegularExpression(QStringLiteral("[\\s-]+")), Qt::SkipEmptyParts);
  if (words.isEmpty())
    return name.left(1).toUpper();
  if (words.size() == 1)
    return words[0].left(2);
  return (words[0].left(1) + words[1].left(1)).toUpper();
}

// Like QPainter::drawText with word wrapping, except that text which doesn't fit is elided
static void DrawName(QPainter* painter, const QRect& rect, const QString& name)
{
  QTextLayout layout(name, painter->font());
  QTextOption option(Qt::AlignHCenter);
  option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
  layout.setTextOption(option);

  const QFontMetrics metrics = painter->fontMetrics();
  layout.beginLayout();
  for (int i = 0; i < MAX_NAME_LINES; ++i)
  {
    QTextLine line = layout.createLine();
    if (!line.isValid())
      break;
    line.setLineWidth(rect.width());

    QString text = name.mid(line.textStart(), line.textLength()).trimmed();
    if (i == MAX_NAME_LINES - 1)
      text = metrics.elidedText(name.mid(line.textStart()), Qt::ElideRight, rect.width());
    painter->drawText(
        QRect(rect.left(), rect.top() + i * metrics.lineSpacing(), rect.width(), metrics.height()),
        Qt::AlignHCenter | Qt::AlignTop | Qt::TextSingleLine, text);
  }
  layout.endLayout();
}

namespace
{
class TileDelegate final : public QStyledItemDelegate
{
public:
  TileDelegate(SkylanderGallery* gallery, SkylanderThumbnails* thumbnails)
      : QStyledItemDelegate(gallery), m_gallery(gallery), m_thumbnails(thumbnails)
  {
  }

  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
  {
    const int size = m_gallery->GetThumbnailSize();
    return QSize(size + 2 * TILE_PADDING, ELEMENT_BAND_HEIGHT + size + 3 * TILE_PADDING +
                                              MAX_NAME_LINES * option.fontMetrics.lineSpacing());
  }

  void paint(QPainter* painter, const QStyleOptionViewItem& option,
             const QModelIndex& index) const override
  {
    const u32 ids = index.data(SkylanderGallery::IDS_ROLE).toUInt();
    const u16 id = ids >> 16;
    const u16 var = ids & 0xFFFF;
    const QString name = index.data(Qt::DisplayRole).toString();
    const QColor element_color = GetElementColor(id, var);

    painter->save();
    painter->setFont(option.font);

    painter->fillRect(option.rect, index.data(Qt::BackgroundRole).value<QBrush>());
    painter->fillRect(
        QRect(option.rect.left(), option.rect.top(), option.rect.width(), ELEMENT_BAND_HEIGHT),
        element_color);

    const int size = m_gallery->GetThumbnailSize();
    const QRect image_rect(option.rect.left() + (option.rect.width() - size) / 2,
                           option.rect.top() + ELEMENT_BAND_HEIGHT + TILE_PADDING, size, size);
    const int device_size = qRound(size * painter->device()->devicePixelRatio());
    const QPixmap pixmap = m_thumbnails->Get(id, var, device_size);
    if (pixmap.isNull())
    {
      DrawPlaceholder(painter, image_rect, element_color, name);
    }
    else
    {
      QRect target(QPoint(), pixmap.size().scaled(image_rect.size(), Qt::KeepAspectRatio));
      target.moveCenter(image_rect.center());
      painter->setRenderHint(QPainter::SmoothPixmapTransform);
      painter->drawPixmap(target, pixmap);
    }

    painter->setPen(index.data(Qt::ForegroundRole).value<QBrush>().color());
    DrawName(painter,
             QRect(option.rect.left() + TILE_PADDING, image_rect.bottom() + 1 + TILE_PADDING,
                   option.rect.width() - 2 * TILE_PADDING,
                   MAX_NAME_LINES * option.fontMetrics.lineSpacing()),
             name);

    if (option.state & (QStyle::State_Selected | QStyle::State_MouseOver))
    {
      const bool selected = option.state & QStyle::State_Selected;
      QColor highlight = option.palette.color(QPalette::Highlight);
      if (!selected)
        highlight.setAlpha(128);
      const int width = selected ? 3 : 2;
      painter->setPen(QPen(highlight, width, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
      painter->setBrush(Qt::NoBrush);
      painter->drawRect(
          QRectF(option.rect).adjusted(width / 2.0, width / 2.0, -width / 2.0, -width / 2.0));
    }

    painter->restore();
  }

  bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                 const QModelIndex& index) override
  {
    if (event->type() != QEvent::ToolTip || !index.isValid())
      return QStyledItemDelegate::helpEvent(event, view, option, index);

    // Long names are elided
    QToolTip::showText(event->globalPos(), index.data(Qt::DisplayRole).toString(), view);
    return true;
  }

private:
  static void DrawPlaceholder(QPainter* painter, const QRect& rect, const QColor& color,
                              const QString& name)
  {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    const qreal radius = rect.width() / 8.0;
    painter->drawRoundedRect(rect, radius, radius);

    QFont font = painter->font();
    font.setBold(true);
    font.setPixelSize(rect.height() * 2 / 5);
    painter->setFont(font);
    painter->setPen(qGray(color.rgb()) > 160 ? Qt::black : Qt::white);
    painter->drawText(rect, Qt::AlignCenter, GetInitials(name));
    painter->restore();
  }

  SkylanderGallery* m_gallery;
  SkylanderThumbnails* m_thumbnails;
};
}  // namespace

SkylanderGallery::SkylanderGallery(QWidget* parent)
    : QListWidget(parent), m_thumbnails(new SkylanderThumbnails(this))
{
  const int size =
      Settings::GetQSettings().value(THUMBNAIL_SIZE_KEY, DEFAULT_THUMBNAIL_SIZE).toInt();
  m_thumbnail_size = std::clamp(size, MIN_THUMBNAIL_SIZE, MAX_THUMBNAIL_SIZE);

  setViewMode(QListView::IconMode);
  setResizeMode(QListView::Adjust);
  // This has to be set before enabling dragging because it disables dragging
  setMovement(QListView::Static);
  setDragDropMode(QAbstractItemView::DragOnly);
  setUniformItemSizes(true);
  setSpacing(4);
  setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  setMouseTracking(true);
  setItemDelegate(new TileDelegate(this, m_thumbnails));

  connect(m_thumbnails, &SkylanderThumbnails::Changed, viewport(), qOverload<>(&QWidget::update));
}

void SkylanderGallery::SetThumbnailSize(int size)
{
  m_thumbnail_size = std::clamp(size, MIN_THUMBNAIL_SIZE, MAX_THUMBNAIL_SIZE);
  Settings::GetQSettings().setValue(THUMBNAIL_SIZE_KEY, m_thumbnail_size);
  scheduleDelayedItemsLayout();
}

void SkylanderGallery::OpenImageDirectory()
{
  const QString directory = SkylanderThumbnails::GetDirectory();
  QDir().mkpath(directory);
  QDesktopServices::openUrl(QUrl::fromLocalFile(directory));
}

void SkylanderGallery::ExportImageFileNames()
{
  const QString directory = SkylanderThumbnails::GetDirectory();
  const QString path = directory + QStringLiteral("image_file_names.csv");
  QDir().mkpath(directory);
  if (m_thumbnails->ExportFileNames(path))
  {
    QMessageBox::information(
        this, tr("Export Image File Names"),
        tr("The image file name of each figure was written to:\n%1").arg(path));
  }
  else
  {
    QMessageBox::warning(this, tr("Export Image File Names"),
                         tr("Failed to write to the file:\n%1").arg(path));
  }
}

void SkylanderGallery::showEvent(QShowEvent* event)
{
  // Catches changes that can't be detected by watching the directory, like overwritten files
  m_thumbnails->Rescan();
  QListWidget::showEvent(event);
}
