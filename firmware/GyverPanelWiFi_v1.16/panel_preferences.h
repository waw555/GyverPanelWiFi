#pragma once

// Key, current value, write expression, minimum, maximum
#define PANEL_GENERAL_SETTINGS(X) \
  X("current", CURRENT_LIMIT, set_CURRENT_LIMIT(value), 0, 65500) \
  X("manual", manualMode, setManualModeTo(value), 0, 1) \
  X("random", useRandomSequence, set_useRandomSequence(value), 0, 1) \
  X("autoplay", autoplayTime / 1000, set_autoplayTime(value * 1000UL), 1, 255) \
  X("idle", idleTime / 60000, set_idleTime(value * 60000UL), 0, 255) \
  X("color", globalColor, set_globalColor(value), 0, 0xFFFFFF)

#define PANEL_CLOCK_SETTINGS(X) \
  X("clockOverlay", clockOverlayEnabled, set_clockOverlayEnabled(value), 0, 1) \
  X("clockSize", CLOCK_SIZE, set_CLOCK_SIZE(value), 0, 2) \
  X("clockOrientation", CLOCK_ORIENT, set_CLOCK_ORIENT(value), 0, 1) \
  X("clockColorMode", COLOR_MODE, set_COLOR_MODE(value), 0, 3) \
  X("clockColor", globalClockColor, set_globalClockColor(value), 0, 0xFFFFFF) \
  X("clockSpeed", 255 - clockScrollSpeed, set_clockScrollSpeed(255 - value), 0, 255) \
  X("nightBrightness", nightClockBrightness, set_nightClockBrightness(value), 1, 255) \
  X("nightColor", nightClockColor, set_nightClockColor(value), 0, 6) \
  X("showDate", showDateInClock, set_showDateInClock(value), 0, 1) \
  X("dateDuration", showDateDuration, set_showDateDuration(value), 1, 255) \
  X("dateInterval", showDateInterval, set_showDateInterval(value), 1, 255) \
  X("ntp", useNtp, set_useNtp(value), 0, 1) \
  X("ntpPeriod", SYNC_TIME_PERIOD, set_SYNC_TIME_PERIOD(value), 1, 255) \
  X("timezone", timeZoneOffset, set_timeZoneOffset(value), -12, 14)

#define PANEL_TEXT_SETTINGS(X) \
  X("textOverlay", textOverlayEnabled, set_textOverlayEnabled(value), 0, 1) \
  X("textPeriod", TEXT_INTERVAL, set_TEXT_INTERVAL(value), 1, 65535) \
  X("textColorMode", COLOR_TEXT_MODE, set_COLOR_TEXT_MODE(value), 0, 2) \
  X("textColor", globalTextColor, set_globalTextColor(value), 0, 0xFFFFFF) \
  X("textSpeed", 255 - textScrollSpeed, set_textScrollSpeed(255 - value), 0, 255)

#define PANEL_SCHEDULE_SLOT(X, n) \
  X("schedule" #n "Hour", AM##n##_hour, set_AM##n##_hour(value), 0, 23) \
  X("schedule" #n "Minute", AM##n##_minute, set_AM##n##_minute(value), 0, 59) \
  X("schedule" #n "Effect", AM##n##_effect_id, set_AM##n##_effect_id(value), -3, MAX_EFFECT - 1)

#define PANEL_ALARM_SETTINGS(X) \
  X("alarmDays", alarmWeekDay, set_alarmWeekDay(value), 0, 127) \
  X("dawnDuration", dawnDuration, set_dawnDuration(value), 1, 59) \
  X("alarmDuration", alarmDuration, set_alarmDuration(value), 1, 10) \
  X("alarmEffect", alarmEffect, set_alarmEffect(value), 0, MAX_EFFECT - 1) \
  X("sunriseEffect", dawn_effect_id, set_dawn_effect_id(value), -3, MAX_EFFECT - 1) \
  X("sunsetEffect", dusk_effect_id, set_dusk_effect_id(value), -3, MAX_EFFECT - 1) \
  PANEL_SCHEDULE_SLOT(X, 1) PANEL_SCHEDULE_SLOT(X, 2) PANEL_SCHEDULE_SLOT(X, 3) PANEL_SCHEDULE_SLOT(X, 4)

#if USE_E131 == 1
#define PANEL_SYNC_SETTINGS(X) \
  X("syncMode", workMode, set_SyncWorkMode(static_cast<eWorkModes>(value)), 0, 2) \
  X("syncData", syncMode, set_SyncDataMode(static_cast<eSyncModes>(value)), 0, 2) \
  X("syncGroup", syncGroup, set_SyncGroup(value), 0, 9)
#else
#define PANEL_SYNC_SETTINGS(X)
#endif

#if USE_WEATHER == 1
#define PANEL_WEATHER_SETTINGS(X) \
  X("weather", useWeather, set_useWeather(value), 0, 2) \
  X("weatherPeriod", SYNC_WEATHER_PERIOD, set_SYNC_WEATHER_PERIOD(value), 1, 255) \
  X("weatherRegion", regionID, set_regionID(value), 0, 2147483647L) \
  X("weatherRegion2", regionID2, set_regionID2(value), 0, 2147483647L) \
  X("weatherClock", showWeatherInClock, set_showWeatherInClock(value), 0, 1) \
  X("temperatureColor", useTemperatureColor, set_useTemperatureColor(value), 0, 1) \
  X("temperatureNight", useTemperatureColorNight, set_useTemperatureColorNight(value), 0, 1)
#else
#define PANEL_WEATHER_SETTINGS(X)
#endif

#if USE_TM1637 == 1
#define PANEL_DISPLAY_SETTINGS(X) X("displayOff", needTurnOffClock, set_needTurnOffClock(value), 0, 1)
#else
#define PANEL_DISPLAY_SETTINGS(X)
#endif

#define PANEL_PREFERENCES(X) \
  PANEL_GENERAL_SETTINGS(X) PANEL_CLOCK_SETTINGS(X) PANEL_TEXT_SETTINGS(X) \
  PANEL_ALARM_SETTINGS(X) PANEL_SYNC_SETTINGS(X) PANEL_WEATHER_SETTINGS(X) PANEL_DISPLAY_SETTINGS(X)
