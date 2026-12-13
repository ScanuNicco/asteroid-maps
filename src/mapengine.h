// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "secondcore.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

class Framework;
class Network;
class QCompass;
class QGeoPositionInfo;
class QGeoPositionInfoSource;
class QJSEngine;
class QQmlEngine;

namespace routing
{
class FollowingInfo;
enum class RouterResultCode;
}

/// Everything QML needs from CoMaps, except for the map picture (MapItem) and lists (SearchModel, CountryModel).
/// Lives on the GUI thread.
class MapEngine : public QObject
{
  Q_OBJECT
  QML_NAMED_ELEMENT(Engine)
  QML_SINGLETON

  // Map
  /// The engine is there. Maps are still loading until |ready|.
  Q_PROPERTY(bool started READ started NOTIFY startedChanged)
  Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
  /// The map is on the screen with all its details.
  Q_PROPERTY(bool mapDrawn READ mapDrawn NOTIFY mapDrawnChanged)
  Q_PROPERTY(TravelMode travelMode READ travelMode WRITE setTravelMode NOTIFY travelModeChanged)
  Q_PROPERTY(bool darkMap READ darkMap WRITE setDarkMap NOTIFY mapLookChanged)
  Q_PROPERTY(bool outdoorMap READ outdoorMap WRITE setOutdoorMap NOTIFY mapLookChanged)
  Q_PROPERTY(bool contourLines READ contourLines WRITE setContourLines NOTIFY mapLookChanged)
  Q_PROPERTY(bool imperialUnits READ imperialUnits WRITE setImperialUnits NOTIFY unitsChanged)
  /// False in ambient mode as well, when an always-on display shows a dimmed picture.
  Q_PROPERTY(bool displayOn READ displayOn NOTIFY displayOnChanged)
  /// Navigating or downloading: the watch must not suspend.
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(QString version READ version CONSTANT)
  Q_PROPERTY(QString mapDataVersion READ mapDataVersion NOTIFY readyChanged)

  // Position
  Q_PROPERTY(PositionMode positionMode READ positionMode NOTIFY positionModeChanged)
  Q_PROPERTY(bool hasPosition READ hasPosition NOTIFY positionChanged)
  Q_PROPERTY(QString speed READ speed NOTIFY positionChanged)
  Q_PROPERTY(QString altitude READ altitude NOTIFY positionChanged)

  // Map under the screen center that isn't downloaded yet
  Q_PROPERTY(QString missingMapId READ missingMapId NOTIFY missingMapChanged)
  Q_PROPERTY(QString missingMapName READ missingMapName NOTIFY missingMapChanged)
  Q_PROPERTY(QString missingMapSize READ missingMapSize NOTIFY missingMapChanged)
  /// -1 when not downloading, otherwise 0 to 1.
  Q_PROPERTY(qreal missingMapProgress READ missingMapProgress NOTIFY missingMapChanged)
  Q_PROPERTY(bool missingMapFailed READ missingMapFailed NOTIFY missingMapChanged)
  /// Requested, but there's no connection.
  Q_PROPERTY(bool missingMapWaiting READ missingMapWaiting NOTIFY missingMapChanged)

  // Downloads wait for the network: see requestDownload()
  Q_PROPERTY(bool online READ online NOTIFY networkChanged)
  Q_PROPERTY(bool connecting READ connecting NOTIFY networkChanged)
  Q_PROPERTY(bool downloadsWaiting READ downloadsWaiting NOTIFY networkChanged)

  // Selected place
  Q_PROPERTY(bool placeSelected READ placeSelected NOTIFY placeChanged)
  Q_PROPERTY(QString placeTitle READ placeTitle NOTIFY placeChanged)
  Q_PROPERTY(QString placeSubtitle READ placeSubtitle NOTIFY placeChanged)
  Q_PROPERTY(QString placeAddress READ placeAddress NOTIFY placeChanged)
  Q_PROPERTY(QString placeDistance READ placeDistance NOTIFY placeDistanceChanged)

  // Route
  Q_PROPERTY(RouteState routeState READ routeState NOTIFY routeStateChanged)
  Q_PROPERTY(QString routeError READ routeError NOTIFY routeStateChanged)
  Q_PROPERTY(QStringList routeMissingMaps READ routeMissingMaps NOTIFY routeStateChanged)
  Q_PROPERTY(int buildProgress READ buildProgress NOTIFY buildProgressChanged)
  Q_PROPERTY(QString destination READ destination NOTIFY routeStateChanged)
  Q_PROPERTY(QString distanceLeft READ distanceLeft NOTIFY guidanceChanged)
  Q_PROPERTY(QString timeLeft READ timeLeft NOTIFY guidanceChanged)
  Q_PROPERTY(QDateTime arrivalTime READ arrivalTime NOTIFY guidanceChanged)
  Q_PROPERTY(QString ascent READ ascent NOTIFY routeStateChanged)
  Q_PROPERTY(QString descent READ descent NOTIFY routeStateChanged)
  Q_PROPERTY(QString turnIcon READ turnIcon NOTIFY guidanceChanged)
  Q_PROPERTY(QString turnDistance READ turnDistance NOTIFY guidanceChanged)
  Q_PROPERTY(QString nextStreet READ nextStreet NOTIFY guidanceChanged)
  Q_PROPERTY(int roundaboutExit READ roundaboutExit NOTIFY guidanceChanged)
  Q_PROPERTY(qreal routeProgress READ routeProgress NOTIFY guidanceChanged)
  Q_PROPERTY(bool offRoute READ offRoute NOTIFY guidanceChanged)

public:
  // Same order as CoMaps' MapMode.
  enum TravelMode { Walking, Cycling, Driving };
  Q_ENUM(TravelMode)

  // Same order as location::EMyPositionMode.
  enum PositionMode { Searching, NoPosition, NotFollowing, Following, FollowingHeading };
  Q_ENUM(PositionMode)

  enum RouteState
  {
    NoRoute,
    WaitingForPosition,
    Building,
    Planned,
    Navigating,
    Arrived,
    MapsNeeded,
    Failed
  };
  Q_ENUM(RouteState)

  static MapEngine & instance();
  static MapEngine * create(QQmlEngine *, QJSEngine *);

  /// Loads maps in the background, readyChanged() follows.
  void start();
  /// Must run before QGuiApplication is destroyed.
  void shutDown();

  /// Valid after start().
  Framework & framework() { return *m_framework; }

  bool started() const { return m_framework != nullptr; }
  bool ready() const { return m_ready; }
  bool mapDrawn() const { return m_mapDrawn; }
  bool busy() const { return m_busy; }
  bool displayOn() const { return m_displayOn; }
  TravelMode travelMode() const { return m_travelMode; }
  void setTravelMode(TravelMode mode);
  bool darkMap() const;
  void setDarkMap(bool on);
  bool outdoorMap() const;
  void setOutdoorMap(bool on);
  bool contourLines() const;
  void setContourLines(bool on);
  bool imperialUnits() const;
  void setImperialUnits(bool on);
  QString version() const;
  QString mapDataVersion() const;

  PositionMode positionMode() const { return m_positionMode; }
  bool hasPosition() const { return m_hasPosition; }
  QString speed() const { return m_speed; }
  QString altitude() const { return m_altitude; }

  QString missingMapId() const { return m_missingMapId; }
  QString missingMapName() const { return m_missingMapName; }
  QString missingMapSize() const { return m_missingMapSize; }
  qreal missingMapProgress() const { return m_missingMapProgress; }
  bool missingMapFailed() const { return m_missingMapFailed; }
  bool missingMapWaiting() const { return isWaiting(m_missingMapId); }

  bool online() const;
  bool connecting() const;
  bool downloadsWaiting() const { return !m_waitingDownloads.empty(); }
  bool isWaiting(QString const & id) const { return m_waitingDownloads.count(id.toStdString()) > 0; }
  /// Downloads the map or group of maps, as soon as there's a connection. Emits wifiNeeded() if that takes a decision.
  void requestDownload(QString const & id, bool update = false);
  void cancelDownload(QString const & id);
  /// The answers to wifiNeeded()
  Q_INVOKABLE void connectWifi();
  Q_INVOKABLE void cancelWaitingDownloads();

  bool placeSelected() const { return m_placeSelected; }
  QString placeTitle() const { return m_placeTitle; }
  QString placeSubtitle() const { return m_placeSubtitle; }
  QString placeAddress() const { return m_placeAddress; }
  QString placeDistance() const { return m_placeDistance; }

  RouteState routeState() const { return m_routeState; }
  QString routeError() const { return m_routeError; }
  QStringList routeMissingMaps() const { return m_routeMissingMaps; }
  int buildProgress() const { return m_buildProgress; }
  QString destination() const { return m_destination; }
  QString distanceLeft() const { return m_distanceLeft; }
  QString timeLeft() const { return m_timeLeft; }
  QDateTime arrivalTime() const { return m_arrivalTime; }
  QString ascent() const { return m_ascent; }
  QString descent() const { return m_descent; }
  QString turnIcon() const { return m_turnIcon; }
  QString turnDistance() const { return m_turnDistance; }
  QString nextStreet() const { return m_nextStreet; }
  int roundaboutExit() const { return m_roundaboutExit; }
  qreal routeProgress() const { return m_routeProgress; }
  bool offRoute() const { return m_offRoute; }

  Q_INVOKABLE void zoomIn();
  Q_INVOKABLE void zoomOut();
  /// Finds the position, then follows it, then also turns the map: what the position button does in CoMaps.
  Q_INVOKABLE void nextPositionMode();

  Q_INVOKABLE void closePlace();
  Q_INVOKABLE void routeToPlace();
  /// Starts following the planned route.
  Q_INVOKABLE void startNavigation();
  Q_INVOKABLE void stopRoute();
  Q_INVOKABLE void retryRoute();
  Q_INVOKABLE void downloadMissingMap();
  Q_INVOKABLE void downloadRouteMaps();

  /// Called by MapItem.
  void onRendererCreated();
  void onMapTouched() { m_followFirstFix = false; }

  /// "12 MB"
  static QString formatSize(quint64 bytes);

signals:
  void startedChanged();
  void readyChanged();
  void mapDrawnChanged();
  void networkChanged();
  /// A download was requested while Wi-Fi is off.
  void wifiNeeded();
  void busyChanged();
  void displayOnChanged();
  void aboutToShutDown();
  void travelModeChanged();
  void mapLookChanged();
  void unitsChanged();
  void positionChanged();
  void positionModeChanged();
  void missingMapChanged();
  void placeChanged();
  void placeDistanceChanged();
  void routeStateChanged();
  void buildProgressChanged();
  void guidanceChanged();
  /// A turn is coming up: time to vibrate. |strong| for the final call right before the turn, and for arrival.
  void turnAlert(bool strong);
  /// Map files were added or removed, or a download moved on.
  void mapsChanged(QString const & countryId);

protected:
  bool eventFilter(QObject * object, QEvent * event) override;

private slots:
  void onDisplayStatus(QString const & status);

private:
  MapEngine();
  ~MapEngine() override;

  void updateActive();
  void onMapDrawn();
  void updateBusy();
  void setUpPositioning();
  void updatePositioning();
  void onPosition(QGeoPositionInfo const & info);
  void onHeading();
  void onPlaceOpened();
  void onRouteBuilt(routing::RouterResultCode code, std::set<std::string> const & missingMaps);
  void onStorageChanged(std::string const & countryId);
  void buildRoute();
  void planTestRoute();
  void setRouteState(RouteState state, QString const & error = {});
  void updateGuidance();
  void alertForTurn(routing::FollowingInfo const & info);
  void updateMissingMap();
  void onNetworkChanged();
  void resumeDownloads();
  void releaseWifiWhenDone();
  void updatePlaceDistance();

  std::unique_ptr<Framework> m_framework;
  bool m_mapsLoaded = false;
  bool m_ready = false;
  bool m_mapDrawn = false;
  // In the foreground with the screen on, not in ambient mode.
  bool m_active = true;
  bool m_displayOn = true;
  SecondCore m_secondCore;
  QElapsedTimer m_sinceDisplayOff;
  bool m_busy = false;
  TravelMode m_travelMode = Walking;

  // GeoClue answers in its own time, up to 25 seconds, and Qt's plugin waits for it: this can't be on the GUI thread.
  // The source lives on |m_positionThread|, as a child of |m_positionWorker|, and is only used there.
  QThread m_positionThread;
  QObject * m_positionWorker = nullptr;
  QGeoPositionInfoSource * m_positionSource = nullptr;
  QCompass * m_compass = nullptr;
  bool m_positionSourceRunning = false;
  // Smoothed direction as a vector, and the last one the map got, in radians from north.
  double m_headingEast = 0;
  double m_headingNorth = 0;
  double m_lastHeading = 100;
  PositionMode m_positionMode = Searching;
  bool m_hasPosition = false;
  // Opening the app shows where the user is, also when they left the map somewhere else last time.
  bool m_followFirstFix = true;
  QString m_speed;
  QString m_altitude;

  int m_storageSubscription = -1;
  QString m_missingMapId;
  QString m_missingMapName;
  QString m_missingMapSize;
  qreal m_missingMapProgress = -1;
  bool m_missingMapFailed = false;

  Network * m_network = nullptr;
  bool m_wasOnline = false;
  // Maps to download once there's a connection. The value is true for updates.
  std::map<std::string, bool> m_waitingDownloads;
  QTimer m_wifiRelease;

  bool m_placeSelected = false;
  QString m_placeTitle;
  QString m_placeSubtitle;
  QString m_placeAddress;
  QString m_placeDistance;

  RouteState m_routeState = NoRoute;
  QString m_routeError;
  QStringList m_routeMissingMaps;
  std::vector<std::string> m_routeMissingMapIds;
  int m_buildProgress = 0;
  QString m_destination;
  QString m_distanceLeft;
  QString m_timeLeft;
  QDateTime m_arrivalTime;
  QString m_ascent;
  QString m_descent;
  QString m_turnIcon;
  QString m_turnDistance;
  QString m_nextStreet;
  int m_roundaboutExit = 0;
  qreal m_routeProgress = 0;
  bool m_offRoute = false;
  unsigned m_alertTurn = 0;
  int m_alertLevel = 0;
};
