// SPDX-License-Identifier: GPL-3.0-or-later
#include "mapengine.h"

#include "network.h"
#include "searchmodel.h"
#include "simulatedposition.h"

#include "map/framework.hpp"

#include "indexer/feature_utils.hpp"

#include "routing/following_info.hpp"

#include "geometry/mercator.hpp"

#include "platform/distance.hpp"
#include "platform/measurement_utils.hpp"
#include "platform/platform.hpp"
#include "platform/settings.hpp"

#include "base/logging.hpp"
#include "base/math.hpp"

#include <QCompass>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QGeoPositionInfoSource>
#include <QGuiApplication>
#include <QQmlEngine>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace
{
MapMode ToMapMode(MapEngine::TravelMode mode)
{
  switch (mode)
  {
  case MapEngine::Cycling: return MapMode::Cycling;
  case MapEngine::Driving: return MapMode::Driving;
  case MapEngine::Walking: break;
  }
  return MapMode::Walking;
}

routing::RouterType ToRouter(MapEngine::TravelMode mode)
{
  switch (mode)
  {
  case MapEngine::Cycling: return routing::RouterType::Bicycle;
  case MapEngine::Driving: return routing::RouterType::Vehicle;
  case MapEngine::Walking: break;
  }
  return routing::RouterType::Pedestrian;
}

QString Text(platform::Distance const & d)
{
  return d.IsValid() ? QString::fromStdString(d.ToString()) : QString();
}

/// "45 min", "2 h 05 min"
QString DurationText(int seconds)
{
  int const minutes = std::max(1, (seconds + 30) / 60);
  if (minutes < 60)
    return MapEngine::tr("%1 min").arg(minutes);
  return MapEngine::tr("%1 h %2 min").arg(minutes / 60).arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

/// CoMaps adds symbols for things like wheelchair access. The watch fonts don't have them.
QString WithoutSymbols(std::string const & text)
{
  QString const separator = QString::fromUtf8(feature::kFieldsSeparator.data(), feature::kFieldsSeparator.size());
  QStringList parts = QString::fromStdString(text).split(separator, Qt::SkipEmptyParts);
  parts.removeIf([](QString const & part)
  {
    auto const isText = [](QChar c) { return c.isLetterOrNumber() || c == u'★'; };
    return std::none_of(part.begin(), part.end(), isText);
  });
  return parts.join(separator);
}

QString TurnIcon(routing::FollowingInfo const & info)
{
  // Pedestrian routes have their own, smaller set of directions.
  using Ped = routing::turns::PedestrianDirection;
  switch (info.m_pedestrianTurn)
  {
  case Ped::GoStraight: return QStringLiteral("straight");
  case Ped::TurnRight: return QStringLiteral("right");
  case Ped::TurnLeft: return QStringLiteral("left");
  case Ped::ReachedYourDestination: return QStringLiteral("finish");
  case Ped::None:
  case Ped::Count: break;
  }

  using Car = routing::turns::CarDirection;
  switch (info.m_turn)
  {
  case Car::TurnRight: return QStringLiteral("right");
  case Car::TurnSharpRight: return QStringLiteral("sharp-right");
  case Car::TurnSlightRight:
  case Car::ExitHighwayToRight: return QStringLiteral("slight-right");
  case Car::TurnLeft: return QStringLiteral("left");
  case Car::TurnSharpLeft: return QStringLiteral("sharp-left");
  case Car::TurnSlightLeft:
  case Car::ExitHighwayToLeft: return QStringLiteral("slight-left");
  case Car::UTurnLeft: return QStringLiteral("uturn-left");
  case Car::UTurnRight: return QStringLiteral("uturn-right");
  case Car::EnterRoundAbout:
  case Car::LeaveRoundAbout:
  case Car::StayOnRoundAbout: return QStringLiteral("roundabout");
  case Car::ReachedYourDestination: return QStringLiteral("finish");
  case Car::GoStraight:
  case Car::StartAtEndOfStreet:
  // Pedestrian routes have points like this where the street name changes.
  case Car::None:
  case Car::Count: break;
  }
  return QStringLiteral("straight");
}

// Zoom levels for showing the user on the map: streets and paths are visible from 14 on.
int constexpr kMinFollowZoom = 14;
int constexpr kFollowZoom = 16;

char constexpr kTravelModeKey[] = "AsteroidTravelMode";
}  // namespace

// static
MapEngine & MapEngine::instance()
{
  static MapEngine * engine = new MapEngine;
  return *engine;
}

// static
MapEngine * MapEngine::create(QQmlEngine *, QJSEngine *)
{
  QJSEngine::setObjectOwnership(&instance(), QJSEngine::CppOwnership);
  return &instance();
}

MapEngine::MapEngine() = default;
MapEngine::~MapEngine() = default;

void MapEngine::start()
{
  m_secondCore.acquire();
  CHECK(!m_framework, ("Already started"));

  GetPlatform().SetupMeasurementSystem();

  int mode = Walking;
  if (settings::Get(kTravelModeKey, mode))
    m_travelMode = static_cast<TravelMode>(std::clamp<int>(mode, Walking, Driving));

  m_framework = std::make_unique<Framework>(FrameworkParams{}, false /* loadMaps */);

  m_framework->SetMyPositionModeListener([this](location::EMyPositionMode mode, bool)
  {
    m_positionMode = static_cast<PositionMode>(mode);
    emit positionModeChanged();
  });

  m_framework->SetCurrentCountryChangedListener([this](storage::CountryId const & id)
  {
    m_missingMapId = QString::fromStdString(id);
    updateMissingMap();
  });

  m_framework->SetPlacePageListeners([this] { onPlaceOpened(); }, [this]
  {
    m_placeSelected = false;
    emit placeChanged();
  }, [this] { onPlaceOpened(); }, [] {});

  auto & routing = m_framework->GetRoutingManager();
  routing.SetRouteBuildingListener([this](routing::RouterResultCode code, storage::CountriesSet const & missing)
  { onRouteBuilt(code, missing); });
  routing.SetRouteProgressListener([this](float percent)
  {
    m_buildProgress = static_cast<int>(percent);
    emit buildProgressChanged();
  });

  auto & storage = m_framework->GetStorage();
  m_storageSubscription = storage.Subscribe([this](storage::CountryId const & id) { onStorageChanged(id); },
                                            [this](storage::CountryId const & id, downloader::Progress const &)
  { onStorageChanged(id); });

  m_network = new Network(this);
  m_wasOnline = m_network->online();
  connect(m_network, &Network::changed, this, &MapEngine::onNetworkChanged);
  // Not right away: there can be a moment between two maps, and CoMaps tries again when one fails.
  m_wifiRelease.setSingleShot(true);
  m_wifiRelease.setInterval(std::chrono::seconds(30));
  connect(&m_wifiRelease, &QTimer::timeout, this, &MapEngine::releaseWifiWhenDone);

  connect(qApp, &QGuiApplication::applicationStateChanged, this, &MapEngine::updateActive);
  QDBusConnection::systemBus().connect(QString(), QStringLiteral("/com/nokia/mce/signal"),
                                       QStringLiteral("com.nokia.mce.signal"), QStringLiteral("display_status_ind"),
                                       this, SLOT(onDisplayStatus(QString)));
  qApp->installEventFilter(this);

  setUpPositioning();
  emit startedChanged();

  m_framework->LoadMapsAsync([this]
  {
    m_framework->SwitchToMapMode(ToMapMode(m_travelMode));
    auto & routing = m_framework->GetRoutingManager();
    routing.SetRouter(ToRouter(m_travelMode));
    // Saves battery: at walking and cycling speed one position per second is smooth enough.
    routing.EnablePositionExtrapolation(m_travelMode == Driving);
    m_ready = true;
    emit readyChanged();
    emit mapLookChanged();
    resumeDownloads();
    updateMissingMap();
  });
}

void MapEngine::shutDown()
{
  if (!m_framework)
    return;
  m_active = false;
  m_secondCore.release();
  // Deletes the source, which turns GPS off. Don't let the user wait if GeoClue hangs.
  m_positionThread.quit();
  m_positionThread.wait(1000 /* ms */);
  if (m_compass)
    m_compass->stop();
  m_framework->GetStorage().Unsubscribe(m_storageSubscription);
  m_network->releaseWifi();
  emit aboutToShutDown();
  m_framework->PrepareToShutdown();
  m_framework.reset();
}

void MapEngine::onDisplayStatus(QString const & status)
{
  bool const on = status == QLatin1String("on") || status == QLatin1String("dimmed");
  if (m_displayOn == on)
    return;
  m_displayOn = on;
  if (!on)
    m_sinceDisplayOff.start();
  updateActive();
  emit displayOnChanged();
}

void MapEngine::updateActive()
{
  bool const active = m_displayOn && QGuiApplication::applicationState() == Qt::ApplicationActive;
  if (m_active == active || !m_framework)
    return;
  m_active = active;
  active ? m_secondCore.acquire() : m_secondCore.release();
  // The renderer doesn't notice by itself that nobody is looking.
  if (active)
  {
    m_framework->SetRenderingEnabled();
    m_framework->EnterForeground();
  }
  else
  {
    m_framework->EnterBackground();
    m_framework->SetRenderingDisabled(false /* destroySurface */);
  }
  updatePositioning();
}

void MapEngine::updateBusy()
{
  bool const downloading = m_framework->GetStorage().IsDownloadInProgress();
  if (downloading || !m_waitingDownloads.empty())
    m_wifiRelease.stop();
  else if (!m_wifiRelease.isActive())
    m_wifiRelease.start();

  bool const busy = m_routeState == Navigating || downloading || (connecting() && !m_waitingDownloads.empty());
  if (m_busy == busy)
    return;
  m_busy = busy;
  emit busyChanged();
}

bool MapEngine::eventFilter(QObject * object, QEvent * event)
{
  if (event->type() != QEvent::Quit || object != qApp || !m_framework)
    return QObject::eventFilter(object, event);

  // AsteroidOS asks apps to quit a few seconds after the screen turns off. With a route or a download that's not
  // what the user wants. With the screen on it was the user, who swiped the app away.
  // The request also comes when the screen was turned on again in those few seconds.
  bool const hasRoute = m_routeState != NoRoute && m_routeState != Arrived;
  bool const displayWasOff = !m_displayOn || (m_sinceDisplayOff.isValid() && m_sinceDisplayOff.elapsed() < 8000);
  if (displayWasOff && (m_busy || hasRoute))
  {
    event->ignore();
    return true;
  }

  // Exit right here: closing the window first can abort the process in libhybris, before anything is saved.
  shutDown();
  std::_Exit(0);
}

void MapEngine::onRendererCreated()
{
  if (m_active)
    m_framework->EnterForeground();
  else
    m_framework->SetRenderingDisabled(false /* destroySurface */);

  // Called on the render thread.
  m_framework->NotifyGraphicsReady([this]
  { QMetaObject::invokeMethod(this, &MapEngine::onMapDrawn, Qt::QueuedConnection); }, true /* needInvalidate */);
  // Nothing is drawn while the display is off.
  QTimer::singleShot(std::chrono::seconds(4), this, &MapEngine::onMapDrawn);
}

void MapEngine::onMapDrawn()
{
  if (m_mapDrawn)
    return;
  m_mapDrawn = true;
  LOG(LINFO, ("The map is drawn"));
  emit mapDrawnChanged();
  planTestRoute();
}

// ---- Map look ---------------------------------------------------------------

void MapEngine::setTravelMode(TravelMode mode)
{
  if (m_travelMode == mode)
    return;

  m_travelMode = mode;
  settings::Set(kTravelModeKey, static_cast<int>(mode));
  m_framework->SwitchToMapMode(ToMapMode(mode));

  auto & routing = m_framework->GetRoutingManager();
  routing.SetRouter(ToRouter(mode));
  routing.EnablePositionExtrapolation(mode == Driving);
  emit travelModeChanged();

  // A planned route has to be built again for the new mode.
  if (m_routeState != NoRoute && m_routeState != WaitingForPosition && m_routeState != Arrived)
    buildRoute();
}

bool MapEngine::darkMap() const
{
  return m_framework && m_framework->CurrentMapAppearance() == MapAppearance::Dark;
}

void MapEngine::setDarkMap(bool on)
{
  m_framework->SwitchToMapAppearance(on ? MapAppearance::Dark : MapAppearance::Light);
  emit mapLookChanged();
}

bool MapEngine::outdoorMap() const
{
  return m_framework && m_framework->HasOutdoorLayer();
}

void MapEngine::setOutdoorMap(bool on)
{
  m_framework->SetOutdoorLayer(on);
  emit mapLookChanged();
}

bool MapEngine::contourLines() const
{
  return m_framework && m_framework->HasContourLinesLayer();
}

void MapEngine::setContourLines(bool on)
{
  m_framework->SetContourLinesLayer(on);
  emit mapLookChanged();
}

bool MapEngine::imperialUnits() const
{
  return m_framework && measurement_utils::GetMeasurementUnits() == measurement_utils::Units::Imperial;
}

void MapEngine::setImperialUnits(bool on)
{
  settings::Set(settings::kMeasurementUnits,
                on ? measurement_utils::Units::Imperial : measurement_utils::Units::Metric);
  m_framework->SetupMeasurementSystem();
  // Redraws the scale bar and contour line heights.
  m_framework->InvalidateRendering();
  updateGuidance();
  updatePlaceDistance();
  emit unitsChanged();
}

QString MapEngine::version() const
{
  return QString::fromStdString(GetPlatform().Version());
}

QString MapEngine::mapDataVersion() const
{
  return m_framework ? QString::number(m_framework->GetStorage().GetCurrentDataVersion()) : QString();
}

void MapEngine::zoomIn()
{
  m_framework->Scale(Framework::SCALE_MAG, true /* isAnim */);
}

void MapEngine::zoomOut()
{
  m_framework->Scale(Framework::SCALE_MIN, true /* isAnim */);
}

// ---- Position ---------------------------------------------------------------

void MapEngine::setUpPositioning()
{
  m_positionWorker = new QObject;
  m_positionSource = SimulatedPosition::createIfRequested(m_positionWorker);
  // The simulation follows the route, so it stays on this thread.
  if (!m_positionSource)
    m_positionWorker->moveToThread(&m_positionThread);
  connect(&m_positionThread, &QThread::finished, m_positionWorker, &QObject::deleteLater);
  m_positionThread.start();

  QMetaObject::invokeMethod(m_positionWorker, [this]
  {
    if (!m_positionSource)
      m_positionSource = QGeoPositionInfoSource::createDefaultSource(m_positionWorker);
    if (!m_positionSource)
    {
      LOG(LWARNING, ("No position source"));
      return;
    }
    m_positionSource->setPreferredPositioningMethods(QGeoPositionInfoSource::AllPositioningMethods);
    m_positionSource->setUpdateInterval(1000);
    // Both are delivered on the GUI thread, where this object lives.
    connect(m_positionSource, &QGeoPositionInfoSource::positionUpdated, this, &MapEngine::onPosition);
    connect(m_positionSource, &QGeoPositionInfoSource::errorOccurred, this, [this](QGeoPositionInfoSource::Error e)
    {
      LOG(LWARNING, ("Position source error", static_cast<int>(e)));
      // A timeout only means there's no fix yet. CoMaps would give up following the position, so don't report it.
      if (m_framework && (e == QGeoPositionInfoSource::AccessError || e == QGeoPositionInfoSource::ClosedError))
        m_framework->OnLocationError(location::EDenied);
    });
  });

  m_compass = new QCompass(this);
  m_compass->setDataRate(10);
  connect(m_compass, &QCompass::readingChanged, this, &MapEngine::onHeading);

  updatePositioning();
}

void MapEngine::updatePositioning()
{
  // GPS is the most power hungry part. In the background it only runs while navigating, for turn alerts.
  bool const wanted = m_active || m_routeState == Navigating;
  if (wanted != m_positionSourceRunning)
  {
    m_positionSourceRunning = wanted;
    QMetaObject::invokeMethod(m_positionWorker, [this, wanted]
    {
      if (m_positionSource)
        wanted ? m_positionSource->startUpdates() : m_positionSource->stopUpdates();
    });
  }

  if (m_active)
    m_compass->start();
  else
    m_compass->stop();
}

void MapEngine::onPosition(QGeoPositionInfo const & position)
{
  auto const coordinate = position.coordinate();
  if (!coordinate.isValid() || !m_framework)
    return;

  location::GpsInfo info;
  info.m_source = location::EGeoClue2;
  info.m_timestamp = position.timestamp().isValid() ? position.timestamp().toMSecsSinceEpoch() / 1000.0
                                                    : QDateTime::currentMSecsSinceEpoch() / 1000.0;
  info.m_latitude = coordinate.latitude();
  info.m_longitude = coordinate.longitude();

  auto const attribute = [&position](QGeoPositionInfo::Attribute a, double & out)
  {
    if (position.hasAttribute(a) && !std::isnan(position.attribute(a)))
      out = position.attribute(a);
  };
  attribute(QGeoPositionInfo::HorizontalAccuracy, info.m_horizontalAccuracy);
  attribute(QGeoPositionInfo::VerticalAccuracy, info.m_verticalAccuracy);
  attribute(QGeoPositionInfo::Direction, info.m_bearing);
  attribute(QGeoPositionInfo::GroundSpeed, info.m_speed);
  bool const hasAltitude = coordinate.type() == QGeoCoordinate::Coordinate3D;
  if (hasAltitude)
    info.m_altitude = coordinate.altitude();

  LOG(LDEBUG, ("Position, accuracy", info.m_horizontalAccuracy));
  m_framework->OnLocationUpdate(info);

  m_hasPosition = true;
  m_speed.clear();
  if (info.HasSpeed())
  {
    auto const units = measurement_utils::GetMeasurementUnits();
    m_speed = QString::fromStdString(measurement_utils::FormatSpeedNumeric(info.m_speed, units)) +
              (units == measurement_utils::Units::Imperial ? tr(" mph") : tr(" km/h"));
  }
  m_altitude = hasAltitude ? QString::fromStdString(platform::Distance::FormatAltitude(info.m_altitude)) : QString();
  emit positionChanged();

  if (m_followFirstFix && m_framework->IsDrapeEngineCreated() && !m_placeSelected)
  {
    // Takes two or three fixes, because the renderer reports mode changes with a delay.
    if (m_framework->GetDrawScale() < kMinFollowZoom)
      m_framework->SetViewportCenter(mercator::FromLatLon(info.m_latitude, info.m_longitude), kFollowZoom);
    else if (m_positionMode == NotFollowing)
      nextPositionMode();
    else if (m_positionMode == Following || m_positionMode == FollowingHeading)
      m_followFirstFix = false;
  }

  updatePlaceDistance();
  if (m_routeState == WaitingForPosition)
    buildRoute();
  else if (m_routeState == Navigating)
    updateGuidance();
}

void MapEngine::onHeading()
{
  auto const * reading = m_compass->reading();
  if (!reading)
    return;

  // Every heading that's passed on costs several frames, and the sensor is never quiet. So smooth it, as a vector
  // because of the jump from 359 to 0 degrees, and only report turns that can be seen.
  double constexpr kWeight = 0.25;
  double constexpr kMinTurnDeg = 5;
  double const azimuth = math::DegToRad(reading->azimuth());
  m_headingEast += kWeight * (std::sin(azimuth) - m_headingEast);
  m_headingNorth += kWeight * (std::cos(azimuth) - m_headingNorth);

  double const heading = std::atan2(m_headingEast, m_headingNorth);
  if (std::fabs(std::remainder(heading - m_lastHeading, 2 * math::pi)) < math::DegToRad(kMinTurnDeg))
    return;
  m_lastHeading = heading;

  location::CompassInfo info;
  info.m_bearing = heading < 0 ? heading + 2 * math::pi : heading;
  m_framework->OnCompassUpdate(info);
}

void MapEngine::nextPositionMode()
{
  if (m_positionMode == NoPosition)
    m_framework->StartPendingPositionMode();
  else
    m_framework->SwitchMyPositionNextMode();
}

// ---- Maps -------------------------------------------------------------------

// static
QString MapEngine::formatSize(quint64 bytes)
{
  double const mb = bytes / (1000.0 * 1000.0);
  if (mb >= 1000)
    return tr("%1 GB").arg(mb / 1000, 0, 'f', 1);
  return tr("%1 MB").arg(std::max(1.0, std::round(mb)), 0, 'f', 0);
}

void MapEngine::onStorageChanged(std::string const & countryId)
{
  auto const id = QString::fromStdString(countryId);
  emit mapsChanged(id);
  updateBusy();
  if (id == m_missingMapId)
    updateMissingMap();

  // Continue with the route as soon as its maps are there.
  if (m_routeState == MapsNeeded && !m_routeMissingMapIds.empty())
  {
    auto const & storage = m_framework->GetStorage();
    bool const complete = std::all_of(m_routeMissingMapIds.begin(), m_routeMissingMapIds.end(),
                                      [&storage](std::string const & id) { return storage.IsNodeDownloaded(id); });
    if (complete)
      buildRoute();
  }
}

void MapEngine::updateMissingMap()
{
  m_missingMapName.clear();
  m_missingMapSize.clear();
  m_missingMapProgress = -1;
  m_missingMapFailed = false;

  auto const id = m_missingMapId.toStdString();
  auto const & storage = m_framework->GetStorage();
  if (m_ready && !id.empty() && storage.IsNode(id))
  {
    storage::NodeAttrs attrs;
    storage.GetNodeAttrs(id, attrs);
    if (!attrs.m_present)
    {
      m_missingMapName = QString::fromStdString(attrs.m_nodeLocalName);
      m_missingMapSize = formatSize(attrs.m_mwmSize);
      m_missingMapFailed = attrs.m_status == storage::NodeStatus::Error;
      if (attrs.m_status == storage::NodeStatus::Downloading || attrs.m_status == storage::NodeStatus::InQueue)
      {
        auto const & p = attrs.m_downloadingProgress;
        m_missingMapProgress = p.m_bytesTotal > 0 ? std::max(0.0, double(p.m_bytesDownloaded) / p.m_bytesTotal) : 0;
      }
    }
  }
  emit missingMapChanged();
}

void MapEngine::downloadMissingMap()
{
  if (!m_missingMapName.isEmpty())
    requestDownload(m_missingMapId);
}

void MapEngine::downloadRouteMaps()
{
  for (auto const & id : m_routeMissingMapIds)
    requestDownload(QString::fromStdString(id));
}

// ---- Downloads and the network ------------------------------------------------

bool MapEngine::online() const
{
  return m_network && m_network->online();
}

bool MapEngine::connecting() const
{
  return m_network && m_network->connecting();
}

void MapEngine::requestDownload(QString const & id, bool update)
{
  auto & storage = m_framework->GetStorage();
  auto const country = id.toStdString();
  if (online())
  {
    if (update)
      storage.UpdateNode(country);
    else
      storage.DownloadNode(country);
    return;
  }

  bool const alreadyAsked = !m_waitingDownloads.empty();
  m_waitingDownloads[country] = update;
  if (m_network->wifiPowered())
    connectWifi();
  else if (!alreadyAsked || !connecting())
    emit wifiNeeded();
  updateBusy();
  updateMissingMap();
  emit networkChanged();
  emit mapsChanged(id);
}

void MapEngine::cancelDownload(QString const & id)
{
  m_framework->GetStorage().CancelDownloadNode(id.toStdString());
  if (m_waitingDownloads.erase(id.toStdString()) == 0)
    return;
  updateBusy();
  updateMissingMap();
  emit networkChanged();
  emit mapsChanged(id);
}

void MapEngine::connectWifi()
{
  // One try at a time.
  if (!connecting())
    m_network->connectWifi();
}

void MapEngine::cancelWaitingDownloads()
{
  auto const waiting = std::exchange(m_waitingDownloads, {});
  updateBusy();
  updateMissingMap();
  emit networkChanged();
  for (auto const & [id, update] : waiting)
    emit mapsChanged(QString::fromStdString(id));
}

void MapEngine::onNetworkChanged()
{
  bool const cameOnline = online() && !m_wasOnline;
  m_wasOnline = online();
  if (cameOnline)
  {
    for (auto const & [id, update] : std::exchange(m_waitingDownloads, {}))
      requestDownload(QString::fromStdString(id), update);
    // What failed without a connection, also when the app ran the last time.
    auto & storage = m_framework->GetStorage();
    storage.RetryDownloadNode(storage.GetRootId());
  }
  updateBusy();
  updateMissingMap();
  emit networkChanged();
}

void MapEngine::resumeDownloads()
{
  auto & storage = m_framework->GetStorage();
  if (online())
  {
    storage.RestoreDownloadQueue();
    return;
  }

  // CoMaps saves these, but it would try right away and forget them after the first other download.
  std::string queue;
  settings::TryGet("DownloadQueue", queue);
  for (auto const & id : QString::fromStdString(queue).split(QLatin1Char(';'), Qt::SkipEmptyParts))
  {
    auto const country = id.toStdString();
    if (storage.IsNode(country))
      m_waitingDownloads.emplace(country, storage.IsNodeDownloaded(country));
  }
}

void MapEngine::releaseWifiWhenDone()
{
  if (m_framework && m_waitingDownloads.empty() && !m_framework->GetStorage().IsDownloadInProgress())
    m_network->releaseWifi();
}

// ---- Selected place ---------------------------------------------------------

void MapEngine::onPlaceOpened()
{
  if (!m_framework->HasPlacePageInfo())
    return;

  auto const & info = m_framework->GetCurrentPlacePageInfo();
  m_placeTitle = QString::fromStdString(info.GetTitle());
  m_placeSubtitle = WithoutSymbols(info.GetSubtitle());
  m_placeAddress = QString::fromStdString(info.GetSecondarySubtitle());
  if (m_placeTitle.isEmpty())
    m_placeTitle = info.IsMyPosition() ? tr("My position") : tr("Place on the map");
  m_placeSelected = true;
  updatePlaceDistance();
  emit placeChanged();
}

void MapEngine::updatePlaceDistance()
{
  QString distance;
  if (m_placeSelected && m_framework->HasPlacePageInfo())
  {
    auto const position = m_framework->GetCurrentPosition();
    auto const & info = m_framework->GetCurrentPlacePageInfo();
    if (position && !info.IsMyPosition())
    {
      distance = Text(platform::Distance::CreateFormatted(
          mercator::DistanceOnEarth(*position, info.GetMercator())));
    }
  }

  if (distance != m_placeDistance)
  {
    m_placeDistance = distance;
    emit placeDistanceChanged();
  }
}

void MapEngine::closePlace()
{
  // Also calls the close listener.
  m_framework->DeactivateMapSelection();
}

// ---- Route ------------------------------------------------------------------

void MapEngine::setRouteState(RouteState state, QString const & error)
{
  m_routeState = state;
  m_routeError = error;
  if (state != MapsNeeded)
  {
    m_routeMissingMaps.clear();
    m_routeMissingMapIds.clear();
  }
  updatePositioning();
  updateBusy();
  emit routeStateChanged();
}

void MapEngine::routeToPlace()
{
  if (!m_framework->HasPlacePageInfo())
    return;

  auto const & info = m_framework->GetCurrentPlacePageInfo();
  RouteMarkData finish;
  finish.m_pointType = RouteMarkType::Finish;
  finish.m_position = info.GetMercator();
  finish.m_title = info.GetTitle();
  finish.m_subTitle = info.GetSubtitle();
  m_destination = m_placeTitle;

  auto & routing = m_framework->GetRoutingManager();
  if (routing.IsRoutingActive())
    routing.CloseRouting(true /* removeRoutePoints */);
  routing.RemoveRoutePoints();
  routing.AddRoutePoint(std::move(finish));
  closePlace();
  buildRoute();
}

void MapEngine::planTestRoute()
{
  // Development: a search to run, and "latitude,longitude" to plan a route to, for measuring.
  if (qEnvironmentVariableIsSet("MAPS_SEARCH"))
  {
    auto * search = new SearchModel(this);
    // Not while the app is still busy with starting.
    QTimer::singleShot(std::chrono::seconds(12), search,
                       [search] { search->search(qEnvironmentVariable("MAPS_SEARCH"), false /* isCategory */); });
    connect(search, &SearchModel::searchingChanged, search, [search]
    {
      if (!search->searching())
      {
        QStringList rows;
        for (int i = 0; i < std::min(5, search->count()); ++i)
          rows << search->data(search->index(i), SearchModel::Title).toString() + QLatin1Char(' ') +
                      search->data(search->index(i), SearchModel::DistanceText).toString();
        LOG(LINFO, ("Test search:", search->count(), "results:", rows.join(QLatin1String("; ")).toStdString()));
      }
    });
  }
  auto const parts = qgetenv("MAPS_ROUTE_TO").split(',');
  if (parts.size() != 2)
    return;

  RouteMarkData finish;
  finish.m_pointType = RouteMarkType::Finish;
  finish.m_position = mercator::FromLatLon(parts[0].toDouble(), parts[1].toDouble());
  finish.m_title = "Test";
  m_framework->GetRoutingManager().AddRoutePoint(std::move(finish));
  buildRoute();
}

void MapEngine::buildRoute()
{
  auto const position = m_framework->GetCurrentPosition();
  if (!position)
  {
    setRouteState(WaitingForPosition);
    return;
  }

  auto & routing = m_framework->GetRoutingManager();
  // Always from where the user is now.
  RouteMarkData start;
  start.m_pointType = RouteMarkType::Start;
  start.m_isMyPosition = true;
  start.m_position = *position;
  routing.AddRoutePoint(std::move(start));

  m_buildProgress = 0;
  emit buildProgressChanged();
  setRouteState(Building);
  routing.SetRouter(ToRouter(m_travelMode));
  // Long routes take a lot of memory.
  m_framework->MemoryWarning();
  routing.BuildRoute();
}

void MapEngine::onRouteBuilt(routing::RouterResultCode code, std::set<std::string> const & missingMaps)
{
  using Code = routing::RouterResultCode;

  // Rerouting on the way reports here as well.
  if (m_routeState == Navigating)
  {
    updateGuidance();
    return;
  }

  switch (code)
  {
  case Code::NoError:
  case Code::HasWarnings: break;
  case Code::Cancelled: return;
  case Code::NeedMoreMaps:
  case Code::RouteFileNotExist:
  case Code::InconsistentMWMandRoute:
  {
    m_routeMissingMapIds.assign(missingMaps.begin(), missingMaps.end());
    m_routeMissingMaps.clear();
    for (auto const & id : m_routeMissingMapIds)
      m_routeMissingMaps << QString::fromStdString(m_framework->GetStorage().GetNodeLocalName(id));
    if (m_routeMissingMapIds.empty())
      setRouteState(Failed, tr("A map for this route is missing"));
    else
      setRouteState(MapsNeeded);
    return;
  }
  case Code::NoCurrentPosition: setRouteState(WaitingForPosition); return;
  case Code::StartPointNotFound: setRouteState(Failed, tr("No road or path near you")); return;
  case Code::EndPointNotFound: setRouteState(Failed, tr("No road or path near the destination")); return;
  case Code::FileTooOld: setRouteState(Failed, tr("Maps are too old, please update them")); return;
  default: setRouteState(Failed, tr("No route found")); return;
  }

  m_ascent.clear();
  m_descent.clear();
  auto const & routing = m_framework->GetRoutingManager();
  RoutingManager::DistanceAltitude altitudes;
  if (routing.HasRouteAltitude() && routing.GetRouteAltitudesAndDistancesM(altitudes))
  {
    uint32_t up = 0, down = 0;
    altitudes.CalculateAscentDescent(up, down);
    m_ascent = QString::fromStdString(platform::Distance::FormatAltitude(up));
    m_descent = QString::fromStdString(platform::Distance::FormatAltitude(down));
  }
  setRouteState(Planned);
  updateGuidance();
}

void MapEngine::startNavigation()
{
  if (m_routeState != Planned)
    return;
  m_alertTurn = 0;
  m_alertLevel = 0;
  m_framework->GetRoutingManager().FollowRoute();
  setRouteState(Navigating);
  updateGuidance();
}

void MapEngine::stopRoute()
{
  m_framework->GetRoutingManager().CloseRouting(true /* removeRoutePoints */);
  m_destination.clear();
  setRouteState(NoRoute);
}

void MapEngine::retryRoute()
{
  buildRoute();
}

void MapEngine::updateGuidance()
{
  auto const & routing = m_framework->GetRoutingManager();
  if (m_routeState != Navigating && m_routeState != Planned)
    return;

  if (m_routeState == Navigating && routing.IsRouteFinished())
  {
    emit turnAlert(true);
    stopRoute();
    setRouteState(Arrived);
    return;
  }

  routing::FollowingInfo info;
  routing.GetRouteFollowingInfo(info);
  if (!info.IsValid())
    return;

  m_distanceLeft = Text(info.m_distToTarget);
  m_timeLeft = DurationText(info.m_time);
  m_arrivalTime = QDateTime::currentDateTime().addSecs(info.m_time);
  m_turnIcon = TurnIcon(info);
  m_turnDistance = Text(info.m_distToTurn);
  m_nextStreet = QString::fromStdString(info.m_nextStreetName);
  m_roundaboutExit = m_turnIcon == QLatin1String("roundabout") ? static_cast<int>(info.m_exitNum) : 0;
  m_routeProgress = info.m_completionPercent / 100.0;
  m_offRoute = m_routeState == Navigating && !routing.IsOnRoute();

  if (m_routeState == Navigating)
    alertForTurn(info);
  emit guidanceChanged();
}

void MapEngine::alertForTurn(routing::FollowingInfo const & info)
{
  if (m_turnIcon == QLatin1String("straight") || !info.m_distToTurn.IsValid())
    return;

  if (info.m_turnIndex != m_alertTurn)
  {
    m_alertTurn = info.m_turnIndex;
    m_alertLevel = 0;
  }

  // Meters before the turn: a heads-up, then the call to turn. About 40 s and 10 s at typical speeds.
  static constexpr struct { double headsUp, now; } kAlerts[] = {{50, 15}, {150, 40}, {500, 100}};
  auto const & alert = kAlerts[m_travelMode];

  double const meters = info.m_distToTurn.To(platform::Distance::Units::Meters).GetDistance();
  int const level = meters <= alert.now ? 2 : meters <= alert.headsUp ? 1 : 0;
  if (level > m_alertLevel)
  {
    m_alertLevel = level;
    emit turnAlert(level == 2);
    // Light the screen: an always-on display only updates once a minute, so it may show an old distance.
    if (!m_displayOn)
    {
      QDBusConnection::systemBus().send(QDBusMessage::createMethodCall(
          QStringLiteral("com.nokia.mce"), QStringLiteral("/com/nokia/mce/request"),
          QStringLiteral("com.nokia.mce.request"), QStringLiteral("req_display_state_on")));
    }
  }
}
