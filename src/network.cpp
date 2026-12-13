// SPDX-License-Identifier: GPL-3.0-or-later
#include "network.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>

#include <chrono>

namespace
{
QString const kService = QStringLiteral("net.connman");
QString const kManager = QStringLiteral("net.connman.Manager");
QString const kTechnology = QStringLiteral("net.connman.Technology");
QString const kNetwork = QStringLiteral("net.connman.Service");
QString const kWifiPath = QStringLiteral("/net/connman/technology/wifi");

// Scanning, signing in and getting an address take 5 to 20 seconds on a watch.
auto constexpr kConnectTimeout = std::chrono::seconds(40);

QDBusMessage Call(QString const & path, QString const & interface, QString const & method)
{
  return QDBusMessage::createMethodCall(kService, path, interface, method);
}
}  // namespace

Network::Network(QObject * parent) : QObject(parent)
{
  m_connecting.setSingleShot(true);
  m_connecting.setInterval(kConnectTimeout);
  connect(&m_connecting, &QTimer::timeout, this, [this]
  {
    m_search.stop();
    emit changed();
  });
  m_search.setInterval(std::chrono::seconds(2));
  connect(&m_search, &QTimer::timeout, this, &Network::findNetwork);

  auto bus = QDBusConnection::systemBus();
  bus.connect(kService, QStringLiteral("/"), kManager, QStringLiteral("PropertyChanged"), this,
              SLOT(onManagerProperty(QString, QDBusVariant)));
  bus.connect(kService, kWifiPath, kTechnology, QStringLiteral("PropertyChanged"), this,
              SLOT(onWifiProperty(QString, QDBusVariant)));

  auto const read = [this, &bus](QString const & path, QString const & interface, auto const & apply)
  {
    auto * watcher = new QDBusPendingCallWatcher(bus.asyncCall(Call(path, interface, QStringLiteral("GetProperties"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, apply]
    {
      watcher->deleteLater();
      QDBusPendingReply<QVariantMap> const reply = *watcher;
      if (!reply.isError())
        apply(reply.value());
    });
  };
  read(QStringLiteral("/"), kManager, [this](QVariantMap const & p) { setState(p.value(QStringLiteral("State")).toString()); });
  read(kWifiPath, kTechnology, [this](QVariantMap const & p)
  {
    m_wifiPowered = p.value(QStringLiteral("Powered")).toBool();
    emit changed();
  });
}

void Network::setState(QString const & state)
{
  // "ready" has an address, but ConnMan's own test page wasn't reached (yet).
  bool const online = state == QLatin1String("online") || state == QLatin1String("ready");
  if (m_online == online)
    return;
  m_online = online;
  if (online)
  {
    m_connecting.stop();
    m_search.stop();
  }
  emit changed();
}

void Network::onManagerProperty(QString const & name, QDBusVariant const & value)
{
  if (name == QLatin1String("State"))
    setState(value.variant().toString());
}

void Network::onWifiProperty(QString const & name, QDBusVariant const & value)
{
  if (name != QLatin1String("Powered"))
    return;
  m_wifiPowered = value.variant().toBool();
  if (!m_wifiPowered)
  {
    // Somebody else's decision from here on.
    m_turnedOn = false;
    m_connecting.stop();
    m_search.stop();
  }
  emit changed();
}

void Network::setWifiPowered(bool on)
{
  auto call = Call(kWifiPath, kTechnology, QStringLiteral("SetProperty"));
  call << QStringLiteral("Powered") << QVariant::fromValue(QDBusVariant(on));
  if (on)
    QDBusConnection::systemBus().asyncCall(call);
  else
    // The process may be about to exit, and take unsent messages with it.
    QDBusConnection::systemBus().call(call, QDBus::Block, 1000 /* ms */);
}

void Network::connectWifi()
{
  if (m_online)
    return;
  if (!m_wifiPowered)
  {
    m_turnedOn = true;
    setWifiPowered(true);
  }
  else
  {
    QDBusConnection::systemBus().asyncCall(Call(kWifiPath, kTechnology, QStringLiteral("Scan")));
  }
  m_connecting.start();
  // Saved networks don't have to connect by themselves: that's a setting of each network.
  m_tried.clear();
  m_search.start();
  emit changed();
}

void Network::findNetwork()
{
  if (m_joining || !m_wifiPowered)
    return;

  auto * watcher = new QDBusPendingCallWatcher(
      QDBusConnection::systemBus().asyncCall(Call(QStringLiteral("/"), kManager, QStringLiteral("GetServices"))), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher]
  {
    watcher->deleteLater();
    if (watcher->isError() || m_joining || m_online || !m_search.isActive())
      return;

    // An array of (path, properties), the best network first.
    QString found;
    auto const argument = watcher->reply().arguments().value(0).value<QDBusArgument>();
    argument.beginArray();
    while (!argument.atEnd())
    {
      QDBusObjectPath path;
      QVariantMap properties;
      argument.beginStructure();
      argument >> path >> properties;
      argument.endStructure();
      if (found.isEmpty() && properties.value(QStringLiteral("Type")) == QLatin1String("wifi") &&
          properties.value(QStringLiteral("Favorite")).toBool() && !m_tried.contains(path.path()))
      {
        found = path.path();
      }
    }
    argument.endArray();
    if (!found.isEmpty())
      joinNetwork(found);
  });
}

void Network::joinNetwork(QString const & path)
{
  m_joining = true;
  m_tried.insert(path);
  // The reply comes when the connection is there, or failed.
  auto * watcher = new QDBusPendingCallWatcher(
      QDBusConnection::systemBus().asyncCall(Call(path, kNetwork, QStringLiteral("Connect")), 60000 /* ms */), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher]
  {
    watcher->deleteLater();
    m_joining = false;
  });
}

void Network::releaseWifi()
{
  if (!m_turnedOn)
    return;
  m_turnedOn = false;
  setWifiPowered(false);
}
