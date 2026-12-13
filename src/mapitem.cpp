// SPDX-License-Identifier: GPL-3.0-or-later
#include "mapitem.h"

#include "glcontextfactory.h"
#include "mapengine.h"

#include "map/framework.hpp"

#include "drape_frontend/gui/skin.hpp"
#include "drape_frontend/user_event_stream.hpp"

#include "base/logging.hpp"

#include <QGuiApplication>
#include <QOpenGLContext>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSGTexture>

#include <cmath>
#include <map>

namespace
{
/// Shows the renderer's current frame. The renderer swaps between a few fixed textures, so their wrappers are kept.
class FrameNode : public QSGSimpleTextureNode
{
public:
  FrameNode()
  {
    setOwnsTexture(false);
    setFiltering(QSGTexture::Nearest);
    // Framebuffers have their origin at the bottom left.
    setTextureCoordinatesTransform(QSGSimpleTextureNode::MirrorVertically);
  }

  void Show(unsigned id, QRectF const & usedPart, QQuickWindow * window, QRectF const & target)
  {
    // Textures are created with power of two sides. Only |usedPart| of them has the map.
    QSize const size(std::lround(target.width() * window->effectiveDevicePixelRatio() / usedPart.width()),
                     std::lround(target.height() * window->effectiveDevicePixelRatio() / usedPart.height()));
    if (size != m_size)
    {
      m_textures.clear();
      m_size = size;
    }

    auto & texture = m_textures[id];
    if (!texture)
      texture.reset(QNativeInterface::QSGOpenGLTexture::fromNative(id, window, size));

    setTexture(texture.get());
    setRect(target);
    setSourceRect(QRectF(0, 0, usedPart.width() * size.width(), usedPart.height() * size.height()));
    markDirty(QSGNode::DirtyMaterial);
  }

private:
  QSize m_size;
  std::map<unsigned, std::unique_ptr<QSGTexture>> m_textures;
};
}  // namespace

MapItem::MapItem(QQuickItem * parent) : QQuickItem(parent)
{
  setFlag(ItemHasContents);
  setAcceptTouchEvents(true);
  setAcceptedMouseButtons(Qt::LeftButton);
  // The engine wants drags from the first pixel, also when a parent would like to steal them.
  setKeepTouchGrab(true);
  setKeepMouseGrab(true);

  connect(&MapEngine::instance(), &MapEngine::readyChanged, this, &MapItem::createEngineWhenReady);
  connect(&MapEngine::instance(), &MapEngine::aboutToShutDown, this, &MapItem::destroyEngine);
}

MapItem::~MapItem()
{
  destroyEngine();
}

void MapItem::createEngineWhenReady()
{
  auto & engine = MapEngine::instance();
  if (m_engineCreated || !m_sceneGraphContext || !engine.ready() || width() <= 0 || height() <= 0)
    return;

  m_contextFactory = std::make_unique<GLContextFactory>(m_sceneGraphContext);
  // Queued: frames are finished on the engine's render thread.
  connect(m_contextFactory.get(), &GLContextFactory::frameReady, this, &QQuickItem::update, Qt::QueuedConnection);

  qreal const ratio = window()->effectiveDevicePixelRatio();
  Framework::DrapeCreationParams params;
  params.m_apiVersion = dp::ApiVersion::OpenGLES2;
  params.m_surfaceWidth = static_cast<int>(std::lround(width() * ratio));
  params.m_surfaceHeight = static_cast<int>(std::lround(height() * ratio));
  params.m_visualScale = static_cast<float>(m_visualScale * ratio);
  params.m_widgetsInitInfo[gui::WIDGET_COMPASS] =
      gui::Position(m2::PointF(m_compassPosition.x() * ratio, m_compassPosition.y() * ratio), dp::Center);
  params.m_widgetsInitInfo[gui::WIDGET_RULER] =
      gui::Position(m2::PointF(m_rulerPosition.x() * ratio, m_rulerPosition.y() * ratio), dp::Center);

  auto & framework = engine.framework();
  framework.CreateDrapeEngine(make_ref(m_contextFactory), std::move(params));
  m_engineCreated = true;
  applyVisibleArea();
  engine.onRendererCreated();
}

void MapItem::destroyEngine()
{
  if (!m_engineCreated)
    return;

  m_engineCreated = false;
  auto & framework = MapEngine::instance().framework();
  // Resources can only be freed while the render threads run. They may be paused, see MapEngine::updateActive().
  framework.SetRenderingEnabled();
  framework.EnterBackground();
  framework.SetRenderingDisabled(true /* destroySurface */);
  m_contextFactory->PrepareToShutdown();
  framework.DestroyDrapeEngine();
  m_contextFactory.reset();
}

QSGNode * MapItem::updatePaintNode(QSGNode * old, UpdatePaintNodeData *)
{
  // The GUI thread is blocked here, so members are safe to use.
  if (!m_sceneGraphContext)
  {
    m_sceneGraphContext = QOpenGLContext::currentContext();
    if (!m_contextRequested)
    {
      m_contextRequested = true;
      if (!m_sceneGraphContext)
        LOG(LERROR, ("Qt Quick doesn't render with OpenGL, the map can't be shown"));
      QMetaObject::invokeMethod(this, &MapItem::createEngineWhenReady, Qt::QueuedConnection);
    }
  }

  unsigned texture = 0;
  QRectF usedPart;
  if (!m_contextFactory || !m_contextFactory->AcquireFrame(texture, usedPart))
    return old;

  auto * node = static_cast<FrameNode *>(old);
  if (!node)
    node = new FrameNode;
  node->Show(texture, usedPart, window(), boundingRect());
  return node;
}

void MapItem::geometryChange(QRectF const & now, QRectF const & before)
{
  QQuickItem::geometryChange(now, before);
  if (now.size() == before.size() || now.isEmpty())
    return;

  if (!m_engineCreated)
  {
    createEngineWhenReady();
    return;
  }

  qreal const ratio = window() ? window()->effectiveDevicePixelRatio() : 1.0;
  MapEngine::instance().framework().OnSize(std::lround(now.width() * ratio), std::lround(now.height() * ratio));
  applyWidgetLayout();
}

void MapItem::setCompassPosition(QPointF const & p)
{
  if (m_compassPosition == p)
    return;
  m_compassPosition = p;
  applyWidgetLayout();
  emit layoutChanged();
}

void MapItem::setRulerPosition(QPointF const & p)
{
  if (m_rulerPosition == p)
    return;
  m_rulerPosition = p;
  applyWidgetLayout();
  emit layoutChanged();
}

void MapItem::setVisibleArea(QRectF const & area)
{
  if (m_visibleArea == area)
    return;
  m_visibleArea = area;
  applyVisibleArea();
  emit layoutChanged();
}

void MapItem::applyVisibleArea()
{
  if (!m_engineCreated || m_visibleArea.isEmpty())
    return;

  qreal const ratio = window()->effectiveDevicePixelRatio();
  auto & framework = MapEngine::instance().framework();
  framework.SetVisibleViewport(m2::RectD(m_visibleArea.left() * ratio, m_visibleArea.top() * ratio,
                                         m_visibleArea.right() * ratio, m_visibleArea.bottom() * ratio));
  // While navigating, the position is this far above the bottom of the visible area, to show more of what's ahead.
  framework.UpdateMyPositionRoutingOffset(false /* useDefault */, std::lround(m_visibleArea.height() * ratio / 4));
}

void MapItem::applyWidgetLayout()
{
  if (!m_engineCreated)
    return;

  qreal const ratio = window()->effectiveDevicePixelRatio();
  gui::TWidgetsLayoutInfo layout;
  layout[gui::WIDGET_COMPASS] = m2::PointD(m_compassPosition.x() * ratio, m_compassPosition.y() * ratio);
  layout[gui::WIDGET_RULER] = m2::PointD(m_rulerPosition.x() * ratio, m_rulerPosition.y() * ratio);
  MapEngine::instance().framework().SetWidgetLayout(std::move(layout));
}

void MapItem::setInteracting(bool on)
{
  if (m_interacting == on)
    return;
  m_interacting = on;
  if (on)
    MapEngine::instance().onMapTouched();
  emit interactingChanged();
}

void MapItem::touchEvent(QTouchEvent * event)
{
  if (!m_engineCreated)
  {
    event->ignore();
    return;
  }

  if (event->type() == QEvent::TouchCancel)
  {
    cancelTouch();
    return;
  }

  qreal const ratio = window()->effectiveDevicePixelRatio();
  df::TouchEvent touch;
  uint8_t changed[2] = {df::TouchEvent::INVALID_MASKED_POINTER, df::TouchEvent::INVALID_MASKED_POINTER};
  int changedCount = 0;
  bool pressed = false, released = false, moved = false;

  // CoMaps handles up to two fingers.
  auto const & points = event->points();
  int const count = std::min<int>(points.size(), 2);
  for (int i = 0; i < count; ++i)
  {
    auto const & point = points[i];
    df::Touch t;
    t.m_id = point.id();
    t.m_location = m2::PointF(point.position().x() * ratio, point.position().y() * ratio);
    i == 0 ? touch.SetFirstTouch(t) : touch.SetSecondTouch(t);

    bool const down = point.state() == QEventPoint::State::Pressed;
    bool const up = point.state() == QEventPoint::State::Released;
    if (down || up)
      changed[changedCount++] = static_cast<uint8_t>(i);
    pressed |= down;
    released |= up;
    moved |= point.state() == QEventPoint::State::Updated;
  }

  if (pressed)
    touch.SetTouchType(df::TouchEvent::TOUCH_DOWN);
  else if (released)
    touch.SetTouchType(df::TouchEvent::TOUCH_UP);
  else if (moved)
    touch.SetTouchType(df::TouchEvent::TOUCH_MOVE);
  else
  {
    event->accept();
    return;
  }

  if (changedCount > 0)
    touch.SetFirstMaskedPointer(changed[0]);
  if (changedCount > 1)
    touch.SetSecondMaskedPointer(changed[1]);

  MapEngine::instance().framework().TouchEvent(touch);
  setInteracting(event->type() != QEvent::TouchEnd && (m_interacting || moved));
  event->accept();
}

void MapItem::cancelTouch()
{
  setInteracting(false);
  if (!m_engineCreated)
    return;
  df::TouchEvent touch;
  touch.SetTouchType(df::TouchEvent::TOUCH_CANCEL);
  MapEngine::instance().framework().TouchEvent(touch);
}

void MapItem::touchUngrabEvent()
{
  cancelTouch();
}

void MapItem::mouseUngrabEvent()
{
  if (m_interacting)
    cancelTouch();
}

// Mouse events only come from a real mouse, on the desktop development build.
namespace
{
void SendMouse(QMouseEvent const & e, df::TouchEvent::ETouchType type, qreal ratio)
{
  df::Touch t;
  t.m_id = 0;
  t.m_location = m2::PointF(e.position().x() * ratio, e.position().y() * ratio);
  df::TouchEvent touch;
  touch.SetTouchType(type);
  touch.SetFirstTouch(t);
  if (type != df::TouchEvent::TOUCH_MOVE)
    touch.SetFirstMaskedPointer(0);
  MapEngine::instance().framework().TouchEvent(touch);
}
}  // namespace

void MapItem::mousePressEvent(QMouseEvent * event)
{
  if (m_engineCreated)
    SendMouse(*event, df::TouchEvent::TOUCH_DOWN, window()->effectiveDevicePixelRatio());
}

void MapItem::mouseMoveEvent(QMouseEvent * event)
{
  if (!m_engineCreated)
    return;
  SendMouse(*event, df::TouchEvent::TOUCH_MOVE, window()->effectiveDevicePixelRatio());
  setInteracting(true);
}

void MapItem::mouseReleaseEvent(QMouseEvent * event)
{
  if (m_engineCreated)
    SendMouse(*event, df::TouchEvent::TOUCH_UP, window()->effectiveDevicePixelRatio());
  setInteracting(false);
}

void MapItem::wheelEvent(QWheelEvent * event)
{
  if (!m_engineCreated)
    return;
  qreal const ratio = window()->effectiveDevicePixelRatio();
  MapEngine::instance().framework().Scale(std::exp(event->angleDelta().y() / 360.0),
                                          m2::PointD(event->position().x() * ratio, event->position().y() * ratio),
                                          false /* isAnim */);
}
