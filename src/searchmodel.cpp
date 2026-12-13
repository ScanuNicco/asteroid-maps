// SPDX-License-Identifier: GPL-3.0-or-later
#include "searchmodel.h"

#include "mapengine.h"

#include "map/everywhere_search_params.hpp"
#include "map/framework.hpp"


#include "geometry/mercator.hpp"

#include "platform/distance.hpp"
#include "platform/preferred_languages.hpp"

#include <QPointer>

#include <algorithm>

namespace
{
size_t constexpr kMaxRows = 30;
size_t constexpr kMaxCandidates = 100;
}

SearchModel::SearchModel(QObject * parent) : QAbstractListModel(parent) {}

SearchModel::~SearchModel() = default;

int SearchModel::rowCount(QModelIndex const & parent) const
{
  return parent.isValid() ? 0 : count();
}

QHash<int, QByteArray> SearchModel::roleNames() const
{
  return {{Title, "title"},
          {Subtitle, "subtitle"},
          {DistanceText, "distance"},
          {Azimuth, "azimuth"},
          {Suggestion, "suggestion"}};
}

QVariant SearchModel::data(QModelIndex const & index, int role) const
{
  if (!index.isValid() || index.row() >= count())
    return {};

  auto const & result = m_results[index.row()];
  switch (role)
  {
  case Title:
    // Places without a name are listed by type.
    return QString::fromStdString(result.GetString().empty() ? result.GetLocalizedFeatureType() : result.GetString());
  case Subtitle:
  {
    if (result.IsSuggest())
      return QString();
    QStringList parts;
    if (result.GetResultType() == search::Result::Type::Feature && !result.GetString().empty())
      parts << QString::fromStdString(result.GetLocalizedFeatureType());
    if (!result.GetAddress().empty())
      parts << QString::fromStdString(result.GetAddress());
    return parts.join(QStringLiteral(" • "));
  }
  case Suggestion: return result.IsSuggest() ? QString::fromStdString(result.GetSuggestionString()) : QString();
  case DistanceText:
  case Azimuth:
  {
    auto const position = MapEngine::instance().framework().GetCurrentPosition();
    if (!position || !result.HasPoint())
      return role == Azimuth ? QVariant(-1.0) : QVariant(QString());
    auto const center = result.GetFeatureCenter();
    if (role == Azimuth)
      return location::AngleToBearing(math::RadToDeg(ang::AngleTo(*position, center)));
    return QString::fromStdString(
        platform::Distance::CreateFormatted(mercator::DistanceOnEarth(*position, center)).ToString());
  }
  }
  return {};
}

void SearchModel::search(QString const & query, bool isCategory)
{
  auto & api = MapEngine::instance().framework().GetSearchAPI();
  api.CancelAllSearches();
  unsigned const id = ++m_searchId;

  if (query.trimmed().isEmpty())
  {
    clear();
    return;
  }

  search::EverywhereSearchParams params;
  params.m_query = query.toStdString();
  // A trailing space tells the engine that the last word is complete.
  if (isCategory)
    params.m_query += ' ';
  // Category names in the app are English.
  params.m_inputLocale = isCategory ? "en" : languages::GetCurrentNorm();
  params.m_isCategory = isCategory;
  // They come before the results, and the screen only has room for three rows.
  params.m_suggestsEnabled = false;
  // On foot the closest fountain is better than a famous one.
  if (isCategory)
    params.m_nearestOnly = kMaxRows;
  params.m_maxCandidates = kMaxCandidates;
  m_byDistance = isCategory;
  QPointer<SearchModel> const self(this);
  params.m_onResults = [self, id](search::Results results, std::vector<search::ProductInfo>)
  {
    if (self && self->m_searchId == id)
      self->show(results);
  };

  m_searching = true;
  emit searchingChanged();
  api.SearchEverywhere(std::move(params));
}

void SearchModel::show(search::Results const & results)
{
  // Called several times: with more and more results, and then once with the end marker.
  if (!results.IsEndMarker() || results.GetCount() > 0)
  {
    beginResetModel();
    m_results.assign(results.begin(), results.end());
    if (m_byDistance)
      keepNearest();
    endResetModel();
  }
  m_searching = !results.IsEndMarker();
  emit searchingChanged();
}

void SearchModel::keepNearest()
{
  // The place that the search starts from: the user, or where they moved the map to.
  auto const & framework = MapEngine::instance().framework();
  auto const viewport = framework.GetCurrentViewport();
  auto const position = framework.GetCurrentPosition();
  auto const from = position && viewport.IsPointInside(*position) ? *position : viewport.Center();

  std::erase_if(m_results, [](search::Result const & r) { return !r.HasPoint(); });
  std::stable_sort(m_results.begin(), m_results.end(), [&from](search::Result const & a, search::Result const & b)
  {
    return mercator::DistanceOnEarth(from, a.GetFeatureCenter()) < mercator::DistanceOnEarth(from, b.GetFeatureCenter());
  });
  if (m_results.size() > kMaxRows)
    m_results.erase(m_results.begin() + kMaxRows, m_results.end());
}

void SearchModel::clear()
{
  ++m_searchId;
  beginResetModel();
  m_results.clear();
  endResetModel();
  m_searching = false;
  emit searchingChanged();
}

void SearchModel::open(int row)
{
  if (row >= 0 && row < count())
    MapEngine::instance().framework().ShowSearchResult(m_results[row]);
}
