// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

#include <memory>

class GLContextFactory;
class QOpenGLContext;
class QSGTexture;

/// The map itself: shows what the CoMaps renderer draws, and passes touches to it.
class MapItem : public QQuickItem
{
  Q_OBJECT
  QML_ELEMENT

  /// True while a finger moves the map, for hiding controls.
  Q_PROPERTY(bool interacting READ interacting NOTIFY interactingChanged)
  /// Screen density relative to 160 dpi. Sets the size of labels, icons and lines.
  Q_PROPERTY(qreal visualScale MEMBER m_visualScale NOTIFY visualScaleChanged)
  /// Where the engine draws its compass and scale bar, in item coordinates. Both are centered on these points.
  Q_PROPERTY(QPointF compassPosition MEMBER m_compassPosition WRITE setCompassPosition NOTIFY layoutChanged)
  Q_PROPERTY(QPointF rulerPosition MEMBER m_rulerPosition WRITE setRulerPosition NOTIFY layoutChanged)

  /// The part that isn't covered by controls. Routes and places are centered in it.
  Q_PROPERTY(QRectF visibleArea MEMBER m_visibleArea WRITE setVisibleArea NOTIFY layoutChanged)

public:
  explicit MapItem(QQuickItem * parent = nullptr);
  ~MapItem() override;

  bool interacting() const { return m_interacting; }
  void setCompassPosition(QPointF const & p);
  void setRulerPosition(QPointF const & p);
  void setVisibleArea(QRectF const & area);

signals:
  void interactingChanged();
  void visualScaleChanged();
  void layoutChanged();

protected:
  QSGNode * updatePaintNode(QSGNode * old, UpdatePaintNodeData *) override;
  void geometryChange(QRectF const & now, QRectF const & before) override;
  void touchEvent(QTouchEvent * event) override;
  void mousePressEvent(QMouseEvent * event) override;
  void mouseMoveEvent(QMouseEvent * event) override;
  void mouseReleaseEvent(QMouseEvent * event) override;
  void mouseUngrabEvent() override;
  void touchUngrabEvent() override;
  void wheelEvent(QWheelEvent * event) override;

private:
  void createEngineWhenReady();
  void destroyEngine();
  void applyWidgetLayout();
  void applyVisibleArea();
  void setInteracting(bool on);
  void cancelTouch();

  std::unique_ptr<GLContextFactory> m_contextFactory;
  QOpenGLContext * m_sceneGraphContext = nullptr;
  bool m_contextRequested = false;
  bool m_engineCreated = false;
  bool m_interacting = false;
  qreal m_visualScale = 1.75;
  QPointF m_compassPosition;
  QPointF m_rulerPosition;
  QRectF m_visibleArea;
};
