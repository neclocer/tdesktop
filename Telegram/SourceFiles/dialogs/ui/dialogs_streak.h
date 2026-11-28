/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "data/components/streaks.h"

namespace Dialogs::Ui {

inline constexpr auto kStreakMinShownDays = 3;

struct StreakCostume {
	QString id;
	int days = 0;
	QString (*name)();
};

[[nodiscard]] const std::vector<StreakCostume> &StreakCostumes();
[[nodiscard]] int StreakCostumeIndex(const Data::StreakInfo &info);
[[nodiscard]] QImage StreakImage(const QString &id, int size);

[[nodiscard]] Data::StreakInfo StreakForRow(not_null<PeerData*> peer);
[[nodiscard]] int StreakWidth(const Data::StreakInfo &info);
void PaintStreak(
	QPainter &p,
	int left,
	int top,
	int height,
	const Data::StreakInfo &info,
	const style::color &fg);

} // namespace Dialogs::Ui
