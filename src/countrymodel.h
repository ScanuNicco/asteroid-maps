// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

#include <string>
#include <vector>

/// Maps that can be downloaded: the regions inside |parentId|, or what's on the watch already.
class CountryModel : public QAbstractListModel
{
  Q_OBJECT
  QML_ELEMENT

  /// Empty for the list of countries.
  Q_PROPERTY(QString parentId READ parentId WRITE setParentId NOTIFY scopeChanged)
  /// Lists downloaded maps and running downloads, whatever the parent.
  Q_PROPERTY(bool onDevice READ onDevice WRITE setOnDevice NOTIFY scopeChanged)
  Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
  enum Role { Id = Qt::UserRole + 1, Name, Size, State, Progress, IsGroup };

  enum MapState
  {
    Available,
    Queued,
    Downloading,
    Downloaded,
    UpdateAvailable,
    PartlyDownloaded,
    DownloadFailed,
    WaitingForNetwork
  };
  Q_ENUM(MapState)

  explicit CountryModel(QObject * parent = nullptr);

  QString parentId() const { return m_parentId; }
  void setParentId(QString const & id);
  bool onDevice() const { return m_onDevice; }
  void setOnDevice(bool on);
  int count() const { return static_cast<int>(m_rows.size()); }

  int rowCount(QModelIndex const & parent = {}) const override;
  QVariant data(QModelIndex const & index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  /// First letter of the name
  Q_INVOKABLE QString letterAt(int row) const;

  /// Works for groups as well: all maps in them.
  Q_INVOKABLE void download(QString const & id);
  Q_INVOKABLE void cancel(QString const & id);
  Q_INVOKABLE void remove(QString const & id);
  Q_INVOKABLE void update(QString const & id);

signals:
  void scopeChanged();
  void countChanged();

private:
  struct Row
  {
    std::string m_id;
    QString m_name;
    // The rest is looked up when the row is first shown: it takes a while for big countries.
    bool m_loaded = false;
    QString m_size;
    MapState m_state = Available;
    double m_progress = 0;
    bool m_isGroup = false;
  };

  std::vector<std::string> listIds() const;
  static void load(Row & row);
  void reload();
  void onMapsChanged(QString const & id);

  QString m_parentId;
  bool m_onDevice = false;
  mutable std::vector<Row> m_rows;
};
