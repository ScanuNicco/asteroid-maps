// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "search/result.hpp"

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

#include <vector>

/// Search results near the user, or near the map center when the position is unknown.
class SearchModel : public QAbstractListModel
{
  Q_OBJECT
  QML_ELEMENT

  Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
  Q_PROPERTY(int count READ count NOTIFY searchingChanged)

public:
  enum Role { Title = Qt::UserRole + 1, Subtitle, DistanceText, Azimuth, Suggestion };

  explicit SearchModel(QObject * parent = nullptr);
  ~SearchModel() override;

  bool searching() const { return m_searching; }
  int count() const { return static_cast<int>(m_results.size()); }

  int rowCount(QModelIndex const & parent = {}) const override;
  QVariant data(QModelIndex const & index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  /// |isCategory| for queries that name a kind of place, like "Water".
  Q_INVOKABLE void search(QString const & query, bool isCategory);
  Q_INVOKABLE void clear();
  /// Shows the result on the map and selects it.
  Q_INVOKABLE void open(int row);

signals:
  void searchingChanged();

private:
  void show(search::Results const & results);
  void keepNearest();

  std::vector<search::Result> m_results;
  bool m_searching = false;
  bool m_byDistance = false;
  // Results of older searches are dropped.
  unsigned m_searchId = 0;
};
