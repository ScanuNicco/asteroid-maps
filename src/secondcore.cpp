// SPDX-License-Identifier: GPL-3.0-or-later
#include "secondcore.h"

#include <QFile>

namespace
{
QString const kSwitch = QStringLiteral("/sys/devices/system/cpu/cpu1/online");
QString const kUnderclock = QStringLiteral("/etc/systemd/system/underclock.service");

bool IsOff()
{
  QFile file(kSwitch);
  return file.open(QIODevice::ReadOnly) && file.read(1) == "0";
}

bool Write(char const * value)
{
  QFile file(kSwitch);
  return file.open(QIODevice::WriteOnly | QIODevice::Unbuffered) && file.write(value) == 1;
}
}  // namespace

void SecondCore::acquire()
{
  if (m_turnedOn)
    return;
  // It can be on already because the app was killed the last time. With the service installed it should be off.
  if (IsOff() || QFile::exists(kUnderclock))
    m_turnedOn = Write("1");
}

void SecondCore::release()
{
  if (m_turnedOn)
    Write("0");
  m_turnedOn = false;
}
