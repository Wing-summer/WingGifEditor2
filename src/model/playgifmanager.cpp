/*==============================================================================
** Copyright (C) 2026-2029 WingSummer
**
** This program is free software: you can redistribute it and/or modify it under
** the terms of the GNU Affero General Public License as published by the Free
** Software Foundation, version 3.
**
** This program is distributed in the hope that it will be useful, but WITHOUT
** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
** FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more
** details.
**
** You should have received a copy of the GNU Affero General Public License
** along with this program. If not, see <https://www.gnu.org/licenses/>.
** =============================================================================
*/

#include "playgifmanager.h"

PlayGifManager::PlayGifManager(QObject *parent) : QObject(parent) {
    _timer.setSingleShot(true);
    connect(&_timer, &QTimer::timeout, this, &PlayGifManager::tick_p);
}

void PlayGifManager::setTickIntervals(
    const std::function<int(qsizetype)> &delegent) {
    _delegent = delegent;
}

void PlayGifManager::play(int index) {
    if (!_delegent) {
        return;
    }
    const auto interval = _delegent(index);
    if (interval < 0) {
        return;
    }
    curpos = index;
    _timer.start(interval);
    if (!_isContinue) {
        _isContinue = true;
        emit playStateChanged();
    }
}

void PlayGifManager::stop() {
    if (_isContinue) {
        _timer.stop();
        _isContinue = false;
        emit playStateChanged();
    }
}

bool PlayGifManager::isPlaying() const { return _isContinue; }

void PlayGifManager::tick_p() {
    emit tick(curpos++);
    if (!_isContinue) {
        return;
    }

    auto interval = _delegent(curpos);
    if (interval < 0) {
        curpos = 0;
        interval = _delegent(curpos);
    }
    if (interval < 0) {
        stop();
        return;
    }
    _timer.start(interval);
}
