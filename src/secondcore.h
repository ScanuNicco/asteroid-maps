// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// Keeps the second CPU core on while the app is in use, when AsteroidOS' underclock service turned it off.
/// Does nothing on watches without that service, or when asteroid-maps.tmpfiles.conf isn't installed.
class SecondCore
{
public:
  void acquire();
  void release();

private:
  bool m_turnedOn = false;
};
