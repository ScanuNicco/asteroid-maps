// SPDX-License-Identifier: GPL-3.0-or-later
#include "glcontextfactory.h"

#include "qt/qt_common/qtoglcontext.hpp"

#include "base/assert.hpp"

#include <QOffscreenSurface>
#include <QOpenGLContext>

namespace
{
class NotifyingRenderContext : public qt::common::QtRenderOGLContext
{
public:
  NotifyingRenderContext(QOpenGLContext * root, QOffscreenSurface * surface, GLContextFactory & factory)
    : qt::common::QtRenderOGLContext(root, surface)
    , m_factory(factory)
  {}

  void Present() override
  {
    qt::common::QtRenderOGLContext::Present();
    emit m_factory.frameReady();
  }

private:
  GLContextFactory & m_factory;
};
}  // namespace

GLContextFactory::GLContextFactory(QOpenGLContext * sceneGraphContext)
  : m_sceneGraphContext(sceneGraphContext)
  , m_drawSurface(CreateSurface())
  , m_uploadSurface(CreateSurface())
{}

GLContextFactory::~GLContextFactory() = default;

std::unique_ptr<QOffscreenSurface> GLContextFactory::CreateSurface() const
{
  auto surface = std::make_unique<QOffscreenSurface>(m_sceneGraphContext->screen());
  surface->setFormat(m_sceneGraphContext->format());
  surface->create();
  CHECK(surface->isValid(), ("Can't create an offscreen surface"));
  return surface;
}

bool GLContextFactory::AcquireFrame(unsigned & textureId, QRectF & usedPart)
{
  if (m_shutdown || !m_drawReady || !m_drawContext->AcquireFrame())
    return false;

  textureId = m_drawContext->GetTextureHandle();
  usedPart = m_drawContext->GetTexRect();
  return textureId != 0 && !usedPart.isEmpty();
}

dp::GraphicsContext * GLContextFactory::GetDrawContext()
{
  if (!m_drawContext)
  {
    m_drawContext = std::make_unique<NotifyingRenderContext>(m_sceneGraphContext, m_drawSurface.get(), *this);
    m_drawReady = true;
  }
  return m_drawContext.get();
}

dp::GraphicsContext * GLContextFactory::GetResourcesUploadContext()
{
  if (!m_uploadContext)
    m_uploadContext = std::make_unique<qt::common::QtUploadOGLContext>(m_sceneGraphContext, m_uploadSurface.get());
  return m_uploadContext.get();
}
