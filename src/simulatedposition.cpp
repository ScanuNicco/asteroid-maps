// SPDX-License-Identifier: GPL-3.0-or-later
#include "simulatedposition.h"

#include "mapengine.h"

#include "map/framework.hpp"

#include "geometry/mercator.hpp"

#include <QDateTime>
#include <QFile>
#include <QStandardPaths>

// static
SimulatedPosition * SimulatedPosition::createIfRequested(QObject * parent)
{
  QByteArray config = qgetenv("MAPS_SIMULATE");
  if (config.isEmpty())
  {
    QFile file(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
               QStringLiteral("/asteroid-maps/simulate"));
    if (!file.open(QIODevice::ReadOnly))
      return nullptr;
    config = file.readAll().trimmed();
  }

  auto const parts = config.split(',');
  if (parts.size() < 2)
    return nullptr;
  QGeoCoordinate const start(parts[0].toDouble(), parts[1].toDouble(), 450);
  return start.isValid() ? new SimulatedPosition(start, parts.size() > 2 ? parts[2].toDouble() : 1.4, parent) : nullptr;
}

SimulatedPosition::SimulatedPosition(QGeoCoordinate const & start, double speed, QObject * parent)
  : QGeoPositionInfoSource(parent)
  , m_position(start)
  , m_speed(speed)
{
  m_timer.setInterval(1000);
  connect(&m_timer, &QTimer::timeout, this, &SimulatedPosition::step);
}

void SimulatedPosition::setUpdateInterval(int msec)
{
  m_timer.setInterval(std::max(msec, minimumUpdateInterval()));
}

void SimulatedPosition::step()
{
  double speed = 0;
  double bearing = -1;

  auto & engine = MapEngine::instance();
  if (engine.routeState() == MapEngine::Navigating)
  {
    speed = m_speed;
    m_travelled += m_speed * m_timer.interval() / 1000.0;

    double left = m_travelled;
    auto const & points = engine.framework().GetRoutingManager().GetRoutePolyline().GetPolyline().GetPoints();
    for (size_t i = 1; i < points.size(); ++i)
    {
      double const length = mercator::DistanceOnEarth(points[i - 1], points[i]);
      if (left > length && i + 1 < points.size())
      {
        left -= length;
        continue;
      }
      auto const at = mercator::ToLatLon(points[i - 1] + (points[i] - points[i - 1]) *
                                                             (length > 0 ? std::min(1.0, left / length) : 0.0));
      QGeoCoordinate const next(at.m_lat, at.m_lon, 450);
      bearing = m_position.azimuthTo(next);
      m_position = next;
      break;
    }
  }
  else
  {
    m_travelled = 0;
  }

  m_last = QGeoPositionInfo(m_position, QDateTime::currentDateTimeUtc());
  m_last.setAttribute(QGeoPositionInfo::HorizontalAccuracy, 5);
  m_last.setAttribute(QGeoPositionInfo::GroundSpeed, speed);
  if (bearing >= 0)
    m_last.setAttribute(QGeoPositionInfo::Direction, bearing);
  emit positionUpdated(m_last);
}
