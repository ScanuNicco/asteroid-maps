// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QGeoPositionInfoSource>
#include <QTimer>

/// Stands in for GPS during development: stays at a fixed place, and walks along the route while navigating.
class SimulatedPosition : public QGeoPositionInfoSource
{
  Q_OBJECT

public:
  /// Reads "latitude,longitude[,speed in m/s]" from $MAPS_SIMULATE, or else from ~/.config/asteroid-maps/simulate.
  /// @return nullptr when neither is set, which is the normal case.
  static SimulatedPosition * createIfRequested(QObject * parent);

  void setUpdateInterval(int msec) override;
  QGeoPositionInfo lastKnownPosition(bool) const override { return m_last; }
  PositioningMethods supportedPositioningMethods() const override { return AllPositioningMethods; }
  int minimumUpdateInterval() const override { return 1000; }
  Error error() const override { return NoError; }

public slots:
  void startUpdates() override { m_timer.start(); }
  void stopUpdates() override { m_timer.stop(); }
  void requestUpdate(int) override { step(); }

private:
  SimulatedPosition(QGeoCoordinate const & start, double speed, QObject * parent);
  void step();

  QTimer m_timer;
  QGeoCoordinate m_position;
  double m_speed;
  double m_travelled = 0;
  QGeoPositionInfo m_last;
};
