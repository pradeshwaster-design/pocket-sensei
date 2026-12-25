#include "desk_ui.h"
#include "pixel_canvas.h"
#include "focus.h"
#include "face.h"
#include "reminders.h"
#include <Preferences.h>
#include <esp_random.h>
#include <string.h>

namespace {
enum Page { HOME, TIMER, DURATION, CUSTOM, CANVASES, ART, COIN, DICE, SIDES,
            FAVORITES, SETTINGS, GUIDE, SPEED, CONFIRM, PORTAL, RPS, BRIGHTNESS,
            REMINDERS, REMINDER_DETAIL, REMINDER_INTERVAL, REMINDER_CUSTOM, RPS_RESULT };
Page page = HOME;
Preferences prefs;
bool ready = false, hints = true, seen = false, playing = false, fromFavorites = false;
uint8_t favorites[(CANVAS_SLOTS + 7) / 8] = {};
char companion[17] = "Sensei";
int indexNow = 0, sides = 6, value = 0, artId = 0, minutes = 10, lastHome = 0, slideSec = 5;
int brightness = 75, rps = 1, rpsPlayer = 0, reminderId = 0, reminderMinutes = 25;
unsigned long rolledAt = 0, changedAt = 0, slideAt = 0, feedbackAt = 0;
enum Pending { RESET, START_TIMER, START_POMODORO };
Pending pending = RESET;
Page cancelPage = TIMER;
int pendingMinutes = 0;
const char* feedback = "";
const char* homeItems[] = { "Timer", "Gallery", "Coin flip", "Dice", "Settings", "Rock paper scissors", "Reminders", "Face" };
const char* timerItems[] = { "Set timer", "Pause / resume", "Reset timer", "Pomodoro", "View timer" };
const char* settingsItems[] = { "Touch guide", "Setup portal", "Brightness", "Toggle hints", "Slide speed", "Back" };
const int durations[] = { 5, 10, 15, 25, 45, 60, 90, 120, 180, 0 };
const int dieSides[] = { 4, 6, 8, 10, 12, 20, 100 };
const int speeds[] = { 3, 5, 10, 30 };
const int levels[] = { 25, 50, 75, 100 };
const int contrasts[] = { 64, 128, 180, 255 };
const int reminderIntervals[] = { 5, 10, 15, 25, 30, 45, 60, 90, 120, 180, 0 };
const char* rpsNames[] = { "Rock", "Paper", "Scissors" };
char label[32];
char artCaption[32];
char portalSsid[33] = "Pocket-Sensei-Setup", portalIp[20] = "192.168.4.1";
bool portalOn = false;
template<size_t N> constexpr int countOf(const int (&)[N]) { return N; }
uint32_t rollBelow(uint32_t n) {
  uint32_t x, limit = UINT32_MAX - (UINT32_MAX % n);
  do { x = esp_random(); } while (x >= limit);
  return x % n;
}
void go(Page p) {
  page = p; indexNow = p == HOME ? lastHome : 0; changedAt = millis();
  if (p == SPEED) for (int i=0; i<countOf(speeds); ++i) if (speeds[i] == slideSec) indexNow = i;
  if (p == BRIGHTNESS) for (int i=0; i<countOf(levels); ++i) if (levels[i] == brightness) indexNow = i;
  if (p == REMINDER_INTERVAL) {
    ReminderState s; reminderGet(reminderId, s);
    indexNow = countOf(reminderIntervals)-1;
    for (int i=0; i<countOf(reminderIntervals)-1; ++i) if (reminderIntervals[i] == s.minutes) indexNow = i;
  }
  if (p == DURATION) {
    FocusSnapshot s; focusSnapshot(millis(), s);
    int last = s.kind == FOCUS_KIND_TIMER && s.totalMs ? s.totalMs / 60000UL : focusSettings().timerMin;
    indexNow = countOf(durations)-1;
    for (int i=0; i<countOf(durations)-1; ++i) if (durations[i] == last) indexNow = i;
  }
  if (p != ART) playing = false;
}
int artAt(int index, bool onlyFavorites) {
  for (int id = 1; id <= CANVAS_SLOTS; ++id) {
    if (canvasSlot(id) && (!onlyFavorites || deskFavorite(id)) && index-- == 0) return id;
  }
  return 0;
}
int artCount(bool onlyFavorites) {
  int n = 0;
  for (int id = 1; id <= CANVAS_SLOTS; ++id)
    if (canvasSlot(id) && (!onlyFavorites || deskFavorite(id))) ++n;
  return n;
}
void rememberHome() {
  if (indexNow >= 7 || lastHome == indexNow) return;
  lastHome = indexNow;
  if (ready) prefs.putUChar("home", lastHome);
}
void message(const char* text) { feedback = text; feedbackAt = millis(); }
void showArt(int id, bool favoriteList) {
  if (!id || !canvasLoad(id)) return;
  artId = id; fromFavorites = favoriteList; go(ART); slideAt = millis();
  if (hints) {
    const CanvasArt* a = canvasSlot(id);
    snprintf(artCaption,sizeof(artCaption),"%d %s",id,a ? a->name : "");
    message(artCaption);
  }
}
void markSeen() {
  seen = true;
  if (ready) prefs.putBool("seen", true);
}
DeskResult requestStart(FocusKind kind, int mins, Page back) {
  if (focusIsActive()) {
    pending = kind == FOCUS_KIND_TIMER ? START_TIMER : START_POMODORO;
    pendingMinutes = mins; cancelPage = back; go(CONFIRM);
    return DESK_STAY;
  }
  return focusStart(kind, mins, millis()) ? DESK_SHOW_TIMER : DESK_STAY;
}
void centered(int y, const char* text) { oled.drawStr((128 - oled.getStrWidth(text)) / 2, y, text); }
void icon(int which, int x, int y) {
  switch (which) {
    case 0: // clock
      oled.drawCircle(x, y, 12); oled.drawCircle(x, y, 10);
      oled.drawLine(x, y, x, y-7); oled.drawLine(x, y, x+6, y+3); break;
    case 1: // picture
      oled.drawFrame(x-15, y-11, 30, 22); oled.drawCircle(x+7, y-5, 3);
      oled.drawLine(x-12,y+7,x-4,y-3); oled.drawLine(x-4,y-3,x+3,y+4);
      oled.drawLine(x+3,y+4,x+8,y); oled.drawLine(x+8,y,x+12,y+7); break;
    case 2: // coin
      oled.drawEllipse(x,y,14,12); oled.drawEllipse(x,y,11,9);
      oled.drawLine(x,y-5,x,y+5); break;
    case 3: // die
      oled.drawRFrame(x-12,y-12,24,24,4);
      oled.drawDisc(x-6,y-6,2); oled.drawDisc(x,y,2); oled.drawDisc(x+6,y+6,2); break;
    case 4: // settings
      oled.drawCircle(x,y,9); oled.drawCircle(x,y,4);
      for (int i=-1; i<=1; ++i) {
        if (!i) continue;
        oled.drawLine(x+i*9,y,x+i*13,y); oled.drawLine(x,y+i*9,x,y+i*13);
      }
      oled.drawLine(x-8,y-8,x-10,y-10); oled.drawLine(x+8,y+8,x+10,y+10);
      oled.drawLine(x+8,y-8,x+10,y-10); oled.drawLine(x-8,y+8,x-10,y+10); break;
    case 5: // rock, paper and scissors
      oled.drawRFrame(x-13,y-9,13,18,3); oled.drawLine(x+1,y-8,x+12,y+8);
      oled.drawLine(x+1,y+8,x+12,y-8); oled.drawCircle(x+1,y-8,3);
      oled.drawCircle(x+1,y+8,3); break;
    case 6: // bell
      oled.drawCircle(x,y-3,8); oled.drawBox(x-9,y-2,18,4);
      oled.drawHLine(x-12,y+3,24); oled.drawDisc(x,y+7,3); break;
    default: // face
      oled.drawRFrame(x-15,y-10,30,20,6); oled.drawDisc(x-6,y-2,2); oled.drawDisc(x+6,y-2,2);
      oled.drawLine(x-4,y+4,x+4,y+4); break;
  }
}
}

void deskBegin() {
  ready = prefs.begin("sensei-ui", false);
  if (!ready) return;
  lastHome = prefs.getUChar("home", 0); if (lastHome >= 7) lastHome = 0;
  seen = prefs.getBool("seen", false); hints = prefs.getBool("hints", true);
  slideSec = prefs.getUChar("speed", 5);
  bool valid = false; for (int s : speeds) if (s == slideSec) valid = true;
  if (!valid) slideSec = 5;
  brightness = prefs.getUChar("bright", 75);
  valid = false; for (int l : levels) if (l == brightness) valid = true;
  if (!valid) brightness = 75;
  String name = prefs.getString("name", "Sensei");
  if (name.length() && name.length() <= 16) name.toCharArray(companion, sizeof(companion));
  if (prefs.getBytesLength("favorites") == sizeof(favorites)) prefs.getBytes("favorites", favorites, sizeof(favorites));
}
const char* deskName() { return companion; }
int deskSlideSeconds() { return slideSec; }
bool deskHints() { return hints; }
int deskBrightnessPercent() { return brightness; }
int deskBrightness() {
  for (int i=0; i<countOf(levels); ++i) if (levels[i] == brightness) return contrasts[i];
  return 180;
}
bool deskSetBrightness(int percent) {
  if (!ready) return false;
  for (int l : levels) if (l == percent) {
    if (prefs.putUChar("bright", percent) != sizeof(uint8_t)) return false;
    brightness = percent; return true;
  }
  return false;
}
int deskRpsValue() { return rps; }
int deskRpsPlayer() { return rpsPlayer; }
int deskRpsOutcome() { return (rpsPlayer - rps + 3) % 3; }
bool deskPlayRps(int choice) {
  if (choice < 0 || choice > 2) return false;
  rpsPlayer = choice; rps = rollBelow(3); go(RPS_RESULT); return true;
}
bool deskUpdateSettings(const char* name, int seconds, bool showHints) {
  if (!ready || !name || !*name || strlen(name) > 16) return false;
  for (const char* p = name; *p; ++p) if ((unsigned char)*p < 32 || (unsigned char)*p >= 127) return false;
  bool valid = false; for (int s : speeds) if (s == seconds) valid = true;
  if (!valid) return false;
  char copy[sizeof(companion)]; strlcpy(copy, name, sizeof(copy));
  prefs.putString("name", copy); prefs.putUChar("speed", seconds); prefs.putBool("hints", showHints);
  strlcpy(companion, copy, sizeof(companion)); slideSec = seconds; hints = showHints;
  return true;
}
bool deskFavorite(int id) {
  return id >= 1 && id <= CANVAS_SLOTS && (favorites[(id-1)/8] & (1u << ((id-1)%8)));
}
bool deskSetFavorite(int id, bool favorite) {
  if (!ready || !canvasSlot(id)) return false;
  int b = (id-1)/8; uint8_t mask = 1u << ((id-1)%8), old = favorites[b];
  if (favorite) favorites[b] |= mask; else favorites[b] &= ~mask;
  if (prefs.putBytes("favorites", favorites, sizeof(favorites)) != sizeof(favorites)) {
    favorites[b] = old; return false;
  }
  return true;
}
void deskForgetFavorite(int id) {
  if (!ready || id < 1 || id > CANVAS_SLOTS || !deskFavorite(id)) return;
  favorites[(id-1)/8] &= ~(1u << ((id-1)%8));
  prefs.putBytes("favorites", favorites, sizeof(favorites));
}
void deskShowHelp() { go(GUIDE); }
void deskPortalView(bool active, const char* ssid, const char* ip) {
  portalOn = active;
  if (ssid && *ssid) strlcpy(portalSsid, ssid, sizeof(portalSsid));
  if (ip && *ip) strlcpy(portalIp, ip, sizeof(portalIp));
  if (page != PORTAL) go(PORTAL);
}
void deskOpen(const char* target) {
  if (!strcmp(target, "timer")) go(TIMER);
  else if (!strcmp(target, "canvas")) go(CANVASES);
  else if (!strcmp(target, "coin")) { go(COIN); deskRoll(); }
  else if (!strcmp(target, "dice")) { go(DICE); deskRoll(); }
  else if (!strcmp(target, "rps")) go(RPS);
  else if (!strcmp(target, "reminders")) go(REMINDERS);
  else if (!strcmp(target, "settings")) go(SETTINGS);
  else if (!strcmp(target, "help") || (!seen && !strcmp(target, "home"))) go(GUIDE);
  else go(HOME);
}
const char* deskPage() {
  const char* names[] = { "home", "timer", "duration", "custom", "canvases", "art", "coin", "dice",
                          "sides", "favorites", "settings", "guide", "speed", "confirm", "portal",
                          "rps", "brightness", "reminders", "reminder-detail", "reminder-interval", "reminder-custom", "rps-result" };
  return names[page];
}
int deskIndex() { return indexNow; }
int deskSides() { return sides; }
int deskValue() { return value; }
int deskCanvasId() { return artId; }
int deskMinutes() { return minutes; }
bool deskSlideshow() { return playing; }
int deskCount() {
  switch (page) {
    case HOME: return 8;
    case TIMER: return countOf(durations) ? 5 : 0;
    case DURATION: return countOf(durations);
    case SIDES: return countOf(dieSides);
    case SPEED: return countOf(speeds);
    case SETTINGS: return 6;
    case BRIGHTNESS: return countOf(levels);
    case REMINDERS: return REMINDER_COUNT;
    case REMINDER_DETAIL: return 3;
    case REMINDER_INTERVAL: return countOf(reminderIntervals);
    case RPS: return 3;
    case PORTAL: return portalOn ? 2 : 1;
    case CONFIRM: return 2;
    case CANVASES: return 2 + artCount(false);
    case FAVORITES: return artCount(true);
    default: return 0;
  }
}
const char* deskItem(int i) {
  if (i < 0 || i >= deskCount()) return "";
  switch (page) {
    case HOME: return homeItems[i];
    case TIMER: return timerItems[i];
    case SETTINGS: return settingsItems[i];
    case BRIGHTNESS: snprintf(label,sizeof(label),"%d%% %s",levels[i],levels[i]==brightness ? "*" : ""); return label;
    case REMINDERS: {
      ReminderState s; reminderGet(i,s);
      snprintf(label,sizeof(label),"%s  %s",reminderName(i),s.enabled ? "On" : "Off"); return label;
    }
    case REMINDER_DETAIL: {
      ReminderState s; reminderGet(reminderId,s);
      if (i == 0) return s.enabled ? "Turn off" : "Turn on";
      if (i == 2) return "Back";
      snprintf(label,sizeof(label),"Interval: %d min",s.minutes); return label;
    }
    case REMINDER_INTERVAL:
      if (!reminderIntervals[i]) return "Custom minutes";
      snprintf(label,sizeof(label),"%d min",reminderIntervals[i]); return label;
    case RPS: return rpsNames[i];
    case DURATION:
      if (!durations[i]) return "Custom minutes";
      snprintf(label,sizeof(label),"%d min",durations[i]); return label;
    case SIDES: snprintf(label,sizeof(label),"D%d",dieSides[i]); return label;
    case SPEED: snprintf(label,sizeof(label),"%d seconds",speeds[i]); return label;
    case CONFIRM: return i ? "Confirm" : "Cancel";
    case PORTAL: return !portalOn ? "Open portal" : i == 0 ? "Instructions" : "Close portal";
    case CANVASES:
      if (i == 0) return "Play slideshow";
      if (i == 1) return "Favorites";
      break;
    default: break;
  }
  int id = artAt(page == CANVASES ? i-2 : i, page == FAVORITES);
  const CanvasArt* a = canvasSlot(id);
  if (!a) return "";
  snprintf(label,sizeof(label),"%s%d %s",deskFavorite(id) ? "* " : "",id,a->name); return label;
}
void deskRoll() {
  if (page == COIN) value = 1 + rollBelow(2);
  else if (page == DICE) value = 1 + rollBelow(sides);
  else return;
  rolledAt = millis();
}
bool deskSetSides(int n) {
  for (int s : dieSides) if (s == n) { sides = n; return true; }
  return false;
}
void deskNext() {
  int count = deskCount();
  if (count) { indexNow = (indexNow + 1) % count; changedAt = millis(); }
  else if (page == CUSTOM) minutes = minutes % 180 + 1;
  else if (page == REMINDER_CUSTOM) reminderMinutes = reminderMinutes % REMINDER_MAX_MIN + 1;
  else if (page == COIN || page == DICE) deskRoll();
  else if (page == RPS_RESULT) go(RPS);
  else if (page == ART) {
    int id = artId;
    for (int n = 0; n < CANVAS_SLOTS; ++n) {
      id = canvasNextSlot(id, 1);
      if (!id) break;
      if (!fromFavorites || deskFavorite(id)) {
        if (canvasLoad(id)) {
          artId = id; slideAt = millis(); feedbackAt = 0;
          if (hints) {
            const CanvasArt* a = canvasSlot(id);
            snprintf(artCaption,sizeof(artCaption),"%d %s",id,a ? a->name : "");
            message(artCaption);
          }
        }
        break;
      }
    }
  }
}
bool deskStartSlideshow() {
  int id = artAt(0, false);
  if (!id) return false;
  showArt(id, false); playing = true; return true;
}
void deskStopSlideshow() { playing = false; }
void deskTick(unsigned long now) {
  if (playing && page == ART && now - slideAt >= (unsigned long)slideSec * 1000UL) deskNext();
}
DeskResult deskSelect() {
  unsigned long now = millis();
  switch (page) {
    case HOME:
      rememberHome();
      if (indexNow == 0) go(TIMER);
      else if (indexNow == 1) go(CANVASES);
      else if (indexNow == 2) { go(COIN); deskRoll(); }
      else if (indexNow == 3) go(SIDES);
      else if (indexNow == 4) go(SETTINGS);
      else if (indexNow == 5) go(RPS);
      else if (indexNow == 6) go(REMINDERS);
      else return DESK_EXIT;
      break;
    case TIMER:
      if (indexNow == 0) go(DURATION);
      else if (indexNow == 1) { focusToggle(now); return DESK_SHOW_TIMER; }
      else if (indexNow == 2) { pending = RESET; cancelPage = TIMER; go(CONFIRM); }
      else if (indexNow == 3) return requestStart(FOCUS_KIND_POMODORO,0,TIMER);
      else return DESK_SHOW_TIMER;
      break;
    case DURATION:
      if (!durations[indexNow]) { minutes = focusSettings().timerMin; go(CUSTOM); }
      else return requestStart(FOCUS_KIND_TIMER,durations[indexNow],DURATION);
      break;
    case CUSTOM:
      return requestStart(FOCUS_KIND_TIMER,minutes,CUSTOM);
    case CONFIRM:
      if (!indexNow) { go(cancelPage); break; }
      if (pending == RESET) { focusReset(now); go(TIMER); }
      else if (focusStart(pending == START_TIMER ? FOCUS_KIND_TIMER : FOCUS_KIND_POMODORO, pendingMinutes, now))
        return DESK_SHOW_TIMER;
      break;
    case CANVASES:
      if (indexNow == 0) { if (!deskStartSlideshow()) message("No saved images"); }
      else if (indexNow == 1) go(FAVORITES);
      else showArt(artAt(indexNow-2,false),false);
      break;
    case FAVORITES: showArt(artAt(indexNow,true),true); break;
    case ART:
      if (deskSetFavorite(artId,!deskFavorite(artId))) message(deskFavorite(artId) ? "Favorite saved" : "Favorite removed");
      else message("Could not save");
      break;
    case SIDES: sides = dieSides[indexNow]; go(DICE); deskRoll(); break;
    case COIN: case DICE: deskRoll(); break;
    case RPS: deskPlayRps(indexNow); break;
    case RPS_RESULT: go(RPS); break;
    case SETTINGS:
      if (indexNow == 0) go(GUIDE);
      else if (indexNow == 1) return DESK_OPEN_PORTAL;
      else if (indexNow == 2) go(BRIGHTNESS);
      else if (indexNow == 3) { if (deskUpdateSettings(companion,slideSec,!hints)) message(hints ? "Hints on" : "Hints off"); }
      else if (indexNow == 4) go(SPEED);
      else go(HOME);
      break;
    case BRIGHTNESS:
      if (deskSetBrightness(levels[indexNow])) { go(SETTINGS); message("Brightness saved"); return DESK_BRIGHTNESS; }
      message("Could not save"); break;
    case REMINDERS: reminderId = indexNow; go(REMINDER_DETAIL); break;
    case REMINDER_DETAIL: {
      ReminderState s; reminderGet(reminderId, s);
      if (indexNow == 0) {
        if (reminderSet(reminderId,!s.enabled,s.minutes,now)) message(s.enabled ? "Reminder off" : "Reminder on");
        else message("Could not save");
      } else if (indexNow == 1) go(REMINDER_INTERVAL);
      else go(REMINDERS);
      break;
    }
    case REMINDER_INTERVAL: {
      ReminderState s; reminderGet(reminderId, s);
      if (!reminderIntervals[indexNow]) { reminderMinutes = s.minutes; go(REMINDER_CUSTOM); }
      else if (reminderSet(reminderId,s.enabled,reminderIntervals[indexNow],now)) {
        go(REMINDER_DETAIL); message("Interval saved");
      } else message("Could not save");
      break;
    }
    case REMINDER_CUSTOM: {
      ReminderState s; reminderGet(reminderId, s);
      if (reminderSet(reminderId,s.enabled,reminderMinutes,now)) { go(REMINDER_DETAIL); message("Interval saved"); }
      else message("Could not save");
      break;
    }
    case PORTAL:
      if (!portalOn) return DESK_OPEN_PORTAL;
      if (indexNow == 1) return DESK_CLOSE_PORTAL;
      deskNext(); break;
    case SPEED:
      if (deskUpdateSettings(companion,speeds[indexNow],hints)) { go(SETTINGS); message("Speed saved"); }
      break;
    case GUIDE: markSeen(); go(HOME); break;
  }
  return DESK_STAY;
}
DeskResult deskBack() {
  switch (page) {
    case HOME: return DESK_EXIT;
    case TIMER: case CANVASES: case COIN: case SIDES: case SETTINGS: case RPS: case REMINDERS: go(HOME); break;
    case RPS_RESULT: go(RPS); break;
    case DURATION: go(TIMER); break;
    case CUSTOM: go(DURATION); break;
    case ART: go(fromFavorites ? FAVORITES : CANVASES); break;
    case FAVORITES: go(CANVASES); break;
    case DICE: go(SIDES); break;
    case SPEED: case BRIGHTNESS: go(SETTINGS); break;
    case REMINDER_DETAIL: go(REMINDERS); break;
    case REMINDER_INTERVAL: go(REMINDER_DETAIL); break;
    case REMINDER_CUSTOM: go(REMINDER_INTERVAL); break;
    case CONFIRM: go(cancelPage); break;
    case PORTAL: go(SETTINGS); break;
    case GUIDE: markSeen(); go(HOME); break;
  }
  return DESK_STAY;
}
void deskRender(unsigned long now) {
  if (page == ART) {
    canvasDraw();
    if (feedbackAt && now - feedbackAt < 1400) {
      oled.setDrawColor(0); oled.drawBox(0,47,128,17); oled.setDrawColor(1);
      oled.setFont(u8g2_font_5x8_tf); centered(58,feedback);
    }
    oled.sendBuffer(); return;
  }
  oled.clearBuffer(); oled.setFont(u8g2_font_5x8_tf);
  if (page == HOME) {
    centered(8,companion);
    int x = 64;
    if (now - changedAt < 150) x += (int)((150-(now-changedAt))/25);
    icon(indexNow,x,25);
    centered(47,homeItems[indexNow]);
    for (int i=0;i<8;++i) {
      int dx=36+i*8;
      if (i == indexNow) oled.drawDisc(dx,53,2); else oled.drawCircle(dx,53,2);
    }
    if (hints) centered(64,"Tap next  2x open");
  } else if (page == GUIDE) {
    centered(9,"TOUCH GUIDE");
    oled.drawStr(3,23,"Tap: next   2x: select");
    oled.drawStr(3,34,"Hold: back");
    oled.drawStr(3,45,"Face: tap, hold in info");
    centered(61,"2x or hold to close");
  } else if (page == PORTAL) {
    centered(9,"SETUP PORTAL");
    if (!portalOn) {
      centered(30,"Portal is closed");
      centered(45,"2x to open");
    } else if (indexNow == 0) {
      oled.drawStr(3,20,"1 Join WiFi");
      oled.drawStr(3,30,portalSsid);
      oled.drawStr(3,41,"2 Open in browser");
      char address[32]; snprintf(address,sizeof(address),"http://%s/",portalIp);
      oled.drawStr(3,52,address);
    } else {
      centered(28,"Close setup portal?");
      centered(43,"2x to close");
    }
    centered(63,portalOn ? "Tap options  Hold back" : "Hold: back");
  } else if (page == RPS_RESULT) {
    centered(8,"RPS RESULT");
    int x=64, y=23;
    if (rps == 0) {
      oled.drawRFrame(x-13,y-11,26,23,5); oled.drawHLine(x-8,y-5,16);
    } else if (rps == 1) {
      oled.drawFrame(x-10,y-12,20,25); oled.drawHLine(x-6,y-5,12); oled.drawHLine(x-6,y,12);
    } else {
      oled.drawCircle(x-7,y+6,4); oled.drawCircle(x+7,y+6,4);
      oled.drawLine(x-5,y+2,x+7,y-11); oled.drawLine(x+5,y+2,x-7,y-11);
    }
    char result[28]; snprintf(result,sizeof(result),"You: %s",rpsNames[rpsPlayer]); centered(43,result);
    snprintf(result,sizeof(result),"Sensei: %s",rpsNames[rps]); centered(52,result);
    centered(63,deskRpsOutcome() == 0 ? "Draw" : deskRpsOutcome() == 1 ? "You win!" : "Sensei wins");
  } else if (page == COIN || page == DICE) {
    centered(8,page == COIN ? "COIN FLIP" : "DICE ROLL");
    bool rolling = now - rolledAt < 650;
    int frame = rolling ? (now - rolledAt)/90 : 8;
    if (page == COIN) {
      int r = rolling ? 5+(frame%4)*5 : 21;
      oled.drawEllipse(64,30,r,19); oled.drawEllipse(64,30,r>3?r-3:1,16);
      if (!rolling) centered(33,value == 1 ? "HEADS" : "TAILS");
    } else {
      oled.drawRFrame(43,11,42,36,5);
      char result[12]; snprintf(result,sizeof(result),"%d",rolling ? 1+frame%sides : value);
      oled.setFont(u8g2_font_10x20_tf); centered(37,result); oled.setFont(u8g2_font_5x8_tf);
      char die[12]; snprintf(die,sizeof(die),"D%d",sides); oled.drawStr(94,31,die);
    }
    if (hints) centered(62,"Tap again  Hold back");
  } else if (page == CUSTOM || page == REMINDER_CUSTOM) {
    centered(9,page == CUSTOM ? "CUSTOM TIMER" : "REMINDER INTERVAL");
    char buf[24]; snprintf(buf,sizeof(buf),"%d min",page == CUSTOM ? minutes : reminderMinutes);
    oled.setFont(u8g2_font_10x20_tf); centered(35,buf); oled.setFont(u8g2_font_5x8_tf);
    centered(51,"Tap +1 minute"); if (hints) centered(63,page == CUSTOM ? "2x start  Hold back" : "2x save  Hold back");
  } else {
    const char* title = page == TIMER ? "TIMER" : page == DURATION ? "DURATION" :
      page == CANVASES ? "GALLERY" : page == FAVORITES ? "FAVORITES" :
      page == SETTINGS ? "SETTINGS" : page == SPEED ? "SLIDE SPEED" :
      page == BRIGHTNESS ? "BRIGHTNESS" : page == REMINDERS ? "REMINDERS" :
      page == REMINDER_DETAIL ? reminderName(reminderId) :
      page == REMINDER_INTERVAL ? "REMINDER INTERVAL" : page == RPS ? "YOUR MOVE" :
      page == CONFIRM ? (pending == RESET ? "RESET TIMER?" : "REPLACE TIMER?") : "DICE SIZE";
    oled.drawStr(2,8,title); oled.drawHLine(0,10,128);
    int n = deskCount();
    if (!n) oled.drawStr(5,31,"No favorites yet");
    else for (int row=0;row<3 && row<n;++row) {
      int y=13+row*12, item=(indexNow+row)%n;
      if (!row) { oled.drawBox(0,y,128,11); oled.setDrawColor(0); }
      oled.drawStr(4,y+9,deskItem(item)); oled.setDrawColor(1);
    }
    if (feedbackAt && now-feedbackAt < 1200) centered(57,feedback);
    if (hints) centered(64,"Tap next  2x OK  Hold back");
  }
  oled.sendBuffer();
}
