// SPDX-License-Identifier: GPL-3.0-or-later
#include "mapengine.h"
#include "profiler.h"

#include "base/logging.hpp"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QScreen>
#include <QTimer>

#ifdef HOST_BUILD
#include <QSurfaceFormat>
#else
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <asteroidapp.h>
#endif

#include <clocale>
#include <cstdlib>
#include <utility>

#ifndef HOST_BUILD
namespace
{
// Before version 0.1.1 the app was called asteroid-maps. This moves its downloaded maps and its settings to where they
// go now, once, before CoMaps looks for them.
void MoveFromOldName()
{
  QString const data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
  QString const config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
  QString const settings = QStringLiteral("%1/%2/%3.conf").arg(config, QCoreApplication::organizationName(),
                                                               QCoreApplication::applicationName());
  std::pair<QString, QString> const moves[] = {
      {data + QStringLiteral("/asteroid-maps/asteroid-maps"),
       QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)},
      {config + QStringLiteral("/asteroid-maps/asteroid-maps.conf"), settings},
  };
  QDir dir;
  for (auto const & [from, to] : moves)
  {
    if (!QFileInfo::exists(from) || QFileInfo::exists(to))
      continue;
    dir.mkpath(QFileInfo(to).absolutePath());
    if (dir.rename(from, to))
      dir.rmdir(QFileInfo(from).absolutePath());  // Only if that leaves it empty.
    else
      qWarning("Couldn't move %s to %s", qPrintable(from), qPrintable(to));
  }
}
}  // namespace
#endif

int main(int argc, char * argv[])
{
  // CoMaps looks for its data here. Maps and settings go to the user's home directory.
  setenv("MWM_RESOURCES_DIR", MAPS_DATA_DIR, 0 /* overwrite */);

#ifdef HOST_BUILD
  // The same OpenGL version as the watch.
  QSurfaceFormat format;
  format.setRenderableType(QSurfaceFormat::OpenGLES);
  format.setVersion(2, 0);
  QSurfaceFormat::setDefaultFormat(format);
  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

  auto * app = new QGuiApplication(argc, argv);
  auto * view = new QQuickView;
  view->engine()->addImportPath(QStringLiteral(HOST_IMPORTS_DIR));
  QObject::connect(view->engine(), &QQmlEngine::quit, app, &QGuiApplication::quit);
  QSize const size(400, 400);
#else
  auto * app = AsteroidApp::application(argc, argv);
  auto * view = AsteroidApp::createView();
  QSize const size = app->primaryScreen()->size();
  MoveFromOldName();
#endif

  // CoMaps takes the language for names from the environment, once. The "C" locale isn't one it knows.
  QByteArray language;
  for (auto const * variable : {"LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"})
  {
    language = qgetenv(variable);
    if (!language.isEmpty())
      break;
  }
  if (language.isEmpty() || language.startsWith('C') || language == "POSIX")
    setenv("LANGUAGE", "en", 1 /* overwrite */);

  InitProfiler();
  if (qEnvironmentVariableIsSet("MAPS_DEBUG"))
    base::g_LogLevel = LDEBUG;

  // CoMaps parses numbers with functions that follow the locale.
  std::setlocale(LC_NUMERIC, "C");

  auto & engine = MapEngine::instance();

  view->setResizeMode(QQuickView::SizeRootObjectToView);
  view->setSource(QUrl(QStringLiteral("qrc:/Maps/main.qml")));
  view->resize(size);

  // Starting the engine blocks this thread for seconds. First get the splash screen on the display.
  auto const start = [&engine]
  {
    if (!engine.started())
      engine.start();
  };
  QObject::connect(view, &QQuickWindow::frameSwapped, &engine, [start, frames = 0]() mutable
  {
    if (++frames == 2)
      start();
  }, Qt::QueuedConnection);
  // There are no frames while the display is off.
  QTimer::singleShot(1500, &engine, start);
  view->show();

  int const result = app->exec();
  engine.shutDown();
  // Like in other booster apps, objects shared with the booster's cache are left to the process exit.
  delete view;
  std::_Exit(result);
}
