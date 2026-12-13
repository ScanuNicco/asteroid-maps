// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "drape/graphics_context_factory.hpp"

#include <QObject>
#include <QRectF>

#include <atomic>
#include <memory>

class QOffscreenSurface;
class QOpenGLContext;

namespace qt::common
{
class QtRenderOGLContext;
class QtUploadOGLContext;
}  // namespace qt::common

/// Gives the CoMaps renderer its OpenGL contexts. Both share resources with the Qt Quick scene graph context, so
/// finished frames can be shown as ordinary textures.
/// CoMaps' desktop QtOGLContextFactory does the same, but has no way to tell when a frame is done: the desktop app
/// repaints 60 times a second instead, which would drain a watch battery.
class GLContextFactory : public QObject, public dp::GraphicsContextFactory
{
  Q_OBJECT

public:
  /// Must be called on the GUI thread, because it creates offscreen surfaces.
  explicit GLContextFactory(QOpenGLContext * sceneGraphContext);
  ~GLContextFactory() override;

  /// Takes the latest finished frame. Scene graph render thread only.
  /// @return false when there's nothing to show yet.
  bool AcquireFrame(unsigned & textureId, QRectF & usedPart);

  /// After this call the contexts stop handing out frames.
  void PrepareToShutdown() { m_shutdown = true; }

  dp::GraphicsContext * GetDrawContext() override;
  dp::GraphicsContext * GetResourcesUploadContext() override;
  bool IsDrawContextCreated() const override { return m_drawReady; }
  bool IsUploadContextCreated() const override { return m_uploadContext != nullptr; }

signals:
  /// Emitted on the CoMaps render thread.
  void frameReady();

private:
  std::unique_ptr<QOffscreenSurface> CreateSurface() const;

  QOpenGLContext * m_sceneGraphContext;
  // Declared before the contexts, so that they outlive them.
  std::unique_ptr<QOffscreenSurface> m_drawSurface;
  std::unique_ptr<QOffscreenSurface> m_uploadSurface;
  std::unique_ptr<qt::common::QtRenderOGLContext> m_drawContext;
  std::unique_ptr<qt::common::QtUploadOGLContext> m_uploadContext;
  std::atomic<bool> m_drawReady = false;
  std::atomic<bool> m_shutdown = false;
};
