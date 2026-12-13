// SPDX-License-Identifier: GPL-3.0-or-later
#include "countrymodel.h"

#include "mapengine.h"

#include "map/framework.hpp"

#include "storage/storage.hpp"

#include "defines.hpp"

#include <algorithm>

namespace
{
storage::Storage & Maps()
{
  return MapEngine::instance().framework().GetStorage();
}

CountryModel::MapState ToState(storage::NodeStatus status)
{
  using storage::NodeStatus;
  switch (status)
  {
  case NodeStatus::Downloading:
  case NodeStatus::Applying: return CountryModel::Downloading;
  case NodeStatus::InQueue: return CountryModel::Queued;
  case NodeStatus::Error: return CountryModel::DownloadFailed;
  case NodeStatus::OnDiskOutOfDate: return CountryModel::UpdateAvailable;
  case NodeStatus::OnDisk: return CountryModel::Downloaded;
  case NodeStatus::Partly: return CountryModel::PartlyDownloaded;
  case NodeStatus::NotDownloaded:
  case NodeStatus::Undefined: break;
  }
  return CountryModel::Available;
}
}  // namespace

CountryModel::CountryModel(QObject * parent) : QAbstractListModel(parent)
{
  connect(&MapEngine::instance(), &MapEngine::mapsChanged, this, &CountryModel::onMapsChanged);
  reload();
}

void CountryModel::setParentId(QString const & id)
{
  if (m_parentId == id)
    return;
  m_parentId = id;
  reload();
  emit scopeChanged();
}

void CountryModel::setOnDevice(bool on)
{
  if (m_onDevice == on)
    return;
  m_onDevice = on;
  reload();
  emit scopeChanged();
}

std::vector<std::string> CountryModel::listIds() const
{
  auto const & maps = Maps();
  std::vector<std::string> ids;
  if (m_onDevice)
  {
    maps.ForEachInSubtree(maps.GetRootId(), [&maps, &ids](storage::CountryId const & id, bool isGroup)
    {
      if (isGroup)
        return;
      storage::NodeStatuses status;
      maps.GetNodeStatuses(id, status);
      bool const waiting = MapEngine::instance().isWaiting(QString::fromStdString(id));
      if (waiting || (status.m_status != storage::NodeStatus::NotDownloaded && status.m_status != storage::NodeStatus::Undefined))
        ids.push_back(id);
    });
    // Disputed areas belong to several countries.
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  }
  else
  {
    maps.GetChildren(m_parentId.isEmpty() ? maps.GetRootId() : m_parentId.toStdString(), ids);
  }

  // The overview maps come with the app.
  std::erase_if(ids, [](auto const & id) { return id == WORLD_FILE_NAME || id == WORLD_COASTS_FILE_NAME; });

  return ids;
}

void CountryModel::reload()
{
  beginResetModel();
  m_rows.clear();
  for (auto & id : listIds())
  {
    auto const name = QString::fromStdString(Maps().GetNodeLocalName(id));
    m_rows.push_back({.m_id = std::move(id), .m_name = name});
  }
  std::stable_sort(m_rows.begin(), m_rows.end(),
                   [](Row const & a, Row const & b) { return QString::localeAwareCompare(a.m_name, b.m_name) < 0; });
  endResetModel();
  emit countChanged();
}

// static
void CountryModel::load(Row & row)
{
  storage::NodeAttrs attrs;
  Maps().GetNodeAttrs(row.m_id, attrs);
  auto const & p = attrs.m_downloadingProgress;
  row.m_size = MapEngine::formatSize(attrs.m_mwmSize);
  row.m_state = ToState(attrs.m_status);
  if (MapEngine::instance().isWaiting(QString::fromStdString(row.m_id)))
    row.m_state = WaitingForNetwork;
  row.m_isGroup = attrs.m_mwmCounter > 1;
  row.m_progress = p.m_bytesTotal > 0 ? std::max(0.0, double(p.m_bytesDownloaded) / p.m_bytesTotal) : 0.0;
  row.m_loaded = true;
}

void CountryModel::onMapsChanged(QString const & id)
{
  auto const it = std::find_if(m_rows.begin(), m_rows.end(),
                               [country = id.toStdString()](Row const & row) { return row.m_id == country; });
  if (it != m_rows.end())
  {
    auto const before = it->m_state;
    load(*it);
    auto const row = index(static_cast<int>(it - m_rows.begin()));
    emit dataChanged(row, row, {Size, State, Progress});
    if (it->m_state == before)
      return;
  }

  // Only rebuild the list when it really changed, or it would jump back to the top.
  if (!m_onDevice)
    return;
  auto ids = listIds();
  bool const same = ids.size() == m_rows.size() && std::all_of(m_rows.begin(), m_rows.end(), [&ids](Row const & row)
  { return std::binary_search(ids.begin(), ids.end(), row.m_id); });
  if (!same)
    reload();
}

int CountryModel::rowCount(QModelIndex const & parent) const
{
  return parent.isValid() ? 0 : count();
}

QHash<int, QByteArray> CountryModel::roleNames() const
{
  return {{Id, "mapId"}, {Name, "name"}, {Size, "size"}, {State, "mapState"}, {Progress, "progress"}, {IsGroup, "isGroup"}};
}

QVariant CountryModel::data(QModelIndex const & index, int role) const
{
  if (!index.isValid() || index.row() >= count())
    return {};

  auto & row = m_rows[index.row()];
  if (role == Id)
    return QString::fromStdString(row.m_id);
  if (role == Name)
    return row.m_name;

  if (!row.m_loaded)
    load(row);
  switch (role)
  {
  case Size: return row.m_size;
  case State: return row.m_state;
  case IsGroup: return row.m_isGroup;
  case Progress: return row.m_progress;
  }
  return {};
}

QString CountryModel::letterAt(int row) const
{
  return row >= 0 && row < count() ? m_rows[row].m_name.left(1).toUpper() : QString();
}

void CountryModel::download(QString const & id)
{
  MapEngine::instance().requestDownload(id);
}

void CountryModel::cancel(QString const & id)
{
  MapEngine::instance().cancelDownload(id);
}

void CountryModel::remove(QString const & id)
{
  Maps().DeleteNode(id.toStdString());
}

void CountryModel::update(QString const & id)
{
  MapEngine::instance().requestDownload(id, true /* update */);
}
