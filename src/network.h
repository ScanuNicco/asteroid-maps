// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantMap>

class QDBusVariant;

/// Whether the watch is online, and a switch for its Wi-Fi. Talks to ConnMan.
class Network : public QObject
{
  Q_OBJECT

public:
  explicit Network(QObject * parent = nullptr);

  /// True as well where there's no ConnMan to ask.
  bool online() const { return m_online; }
  bool wifiPowered() const { return m_wifiPowered; }
  /// Wi-Fi was asked to connect, and may still manage to.
  bool connecting() const { return m_connecting.isActive(); }

  /// Turns Wi-Fi on when needed, and connects to a saved network in range. Keeps trying for a while.
  void connectWifi();
  /// Turns Wi-Fi off again if connectWifi() turned it on.
  void releaseWifi();

signals:
  void changed();

private slots:
  void onManagerProperty(QString const & name, QDBusVariant const & value);
  void onWifiProperty(QString const & name, QDBusVariant const & value);

private:
  void setState(QString const & state);
  void setWifiPowered(bool on);
  void findNetwork();
  void joinNetwork(QString const & path);

  bool m_online = true;
  bool m_wifiPowered = true;
  bool m_turnedOn = false;
  QTimer m_connecting;
  // While connecting: looks for networks that came into view.
  QTimer m_search;
  QSet<QString> m_tried;
  bool m_joining = false;
};
