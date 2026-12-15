#pragma once
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSans9pt7b.h>

namespace waveshare {
Adafruit_ST7789 panel(&SPI,21,45,40);
GFXcanvas16* frame=nullptr;
constexpr int touchReset=47, touchIRQ=48, backlight=46;
constexpr uint8_t touchAddr=0x15;
bool touchReady=false;
uint8_t quarterTurns=0;
// The original upright view uses ST7789 rotation 2.
constexpr uint8_t panelRotation(uint8_t turns) { return (2+turns)%4; }
constexpr uint8_t nextRotation(uint8_t turns) { return (turns+1)%4; }
static_assert(panelRotation(0)==2 && panelRotation(1)==3 && panelRotation(2)==0 &&
              panelRotation(3)==1 && nextRotation(3)==0, "Unexpected rotation cycle");
ListenButton rotateButton, feedbackButton;
volatile bool touchPending=false;
uint32_t touches=0;
void IRAM_ATTR touchInterrupt() { touchPending=true; }

bool touchReg(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(touchAddr);
  Wire.write(reg);
  if (Wire.endTransmission(false)!=0 || Wire.requestFrom(touchAddr,(uint8_t)1)!=1) return false;
  value=Wire.read();
  return true;
}

bool beginPanel() {
  pinMode(AMP_ENABLE,OUTPUT); digitalWrite(AMP_ENABLE,LOW);
  pinMode(ROTATE_BUTTON,INPUT_PULLUP);
  rotateButton.begin(digitalRead(ROTATE_BUTTON)==LOW,millis());
  pinMode(FEEDBACK_BUTTON,INPUT_PULLUP);
  feedbackButton.begin(digitalRead(FEEDBACK_BUTTON)==LOW,millis());
  pinMode(backlight,OUTPUT); digitalWrite(backlight,LOW);
  SPI.begin(38,-1,39,21);
  panel.init(240,240);
  panel.setSPISpeed(40000000);
  panel.setRotation(panelRotation(quarterTurns));
  panel.fillScreen(0);
  frame=new GFXcanvas16(240,240);
  if (!frame || !frame->getBuffer()) { frame=nullptr; return false; }
  frame->setTextWrap(false);
  digitalWrite(backlight,HIGH);
  if (!Wire.begin(42,41,400000)) return false;
  Wire.setTimeOut(12);
  pinMode(touchIRQ,INPUT_PULLUP);
  pinMode(touchReset,OUTPUT);
  digitalWrite(touchReset,LOW); delay(12);
  digitalWrite(touchReset,HIGH); delay(120);
  // CST816: disable automatic sleep so a single tap always wakes the UI.
  Wire.beginTransmission(touchAddr); Wire.write(0xfe); Wire.write(1);
  touchReady=Wire.endTransmission()==0;
  attachInterrupt(digitalPinToInterrupt(touchIRQ),touchInterrupt,FALLING);
  return true;
}

bool tapped(uint32_t now, bool enabled) {
  static bool held=true;
  static uint32_t poll=0, lastContact=0;
  if (!touchPending && now-poll<(held?15u:60u)) return false;
  touchPending=false; poll=now;
  uint8_t count;
  if (!touchReg(2,count) || count>2) return false;
  touchReady=true;
  if (!count) {
    if (now-lastContact>=180) held=false;
    return false;
  }
  lastContact=now;
  if (held) return false;
  held=true;
  if (!enabled || count!=1) return false;
  ++touches;
  return true;
}

enum class View { Starting, Paused, Listening, Prompt, Command, Sent, Cancelled, Waiting, Fault };
int lastView=-1;
void rotateDisplay(Preferences& prefs) {
  quarterTurns=nextRotation(quarterTurns);
  panel.setRotation(panelRotation(quarterTurns));
  lastView=-1; // Redraw even though the view is still Paused.
  if (!prefs.putUChar("rotation",quarterTurns)) voiceConsole.println("Rotation save failed");
}
View result=View::Cancelled;
void label(const char* s, int centerX, int centerY, const GFXfont* font, uint16_t color) {
  int16_t x,y; uint16_t w,h;
  frame->setFont(font);
  frame->getTextBounds(s,0,0,&x,&y,&w,&h);
  frame->setTextColor(color);
  frame->setCursor(centerX-w/2-x,centerY-h/2-y);
  frame->print(s);
}

// Physical keys are spaced 10 mm apart across the 28.12 mm active panel.
// Counter-rotate the centres only, keeping the glyphs upright to the reader.
struct Point { int x,y; };
constexpr Point keyCentre(int slot, uint8_t turn) {
  return turn==0 ? Point{120+85*slot,16} : turn==1 ? Point{16,120-85*slot} :
         turn==2 ? Point{120-85*slot,223} : Point{223,120+85*slot};
}
static_assert(keyCentre(-1,0).x==35 && keyCentre(-1,1).y==205 &&
              keyCentre(-1,2).x==205 && keyCentre(-1,3).y==35,"Check BOOT alignment");
void drawKeys(View view, uint16_t accent, uint16_t dark) {
  const auto play=keyCentre(-1,quarterTurns), sound=keyCentre(0,quarterTurns),
             rotate=keyCentre(1,quarterTurns);
  const bool paused=view==View::Paused;
  const uint16_t dim=0x7c31, settings=paused?accent:dim;
  if (paused) {
    frame->fillTriangle(play.x-6,play.y-9,play.x-6,play.y+9,play.x+9,play.y,accent);
  } else {
    for (int dx : {-7,2}) frame->fillRoundRect(play.x+dx,play.y-9,5,18,2,accent);
  }
  int x=sound.x,y=sound.y;
  if (speech) {
    frame->fillRoundRect(x-11,y-9,23,15,4,settings);
    frame->fillTriangle(x-7,y+4,x-7,y+10,x,y+4,settings);
    for (int dx : {-5,0,5}) frame->fillCircle(x+dx,y-2,1,dark);
  } else {
    frame->fillCircle(x-3,y+5,5,settings);
    frame->fillRect(x-1,y-10,3,16,settings);
    frame->fillTriangle(x+1,y-10,x+1,y-4,x+9,y-1,settings);
  }
  x=rotate.x; y=rotate.y;
  frame->fillCircle(x,y,10,settings);
  frame->fillCircle(x,y,7,dark);
  frame->fillRect(x+1,y-4,11,9,dark);
  frame->fillTriangle(x+2,y-3,x+10,y-10,x+10,y,settings);
}

void show(View view) {
  int key=int(view)*4+int(speech)*2+int(touchReady);
  if (!frame || key==lastView) return;
  lastView=key;
  const uint16_t dark=0x0863, white=0xffff;
  // Signal palette in the panel's RGB565 format.
  constexpr uint16_t neutral=0x9557, green=0x4732, amber=0xfde7, blue=0x865f, red=0xfb4d;
  uint16_t accent=neutral;
  const char *title="Paused", *hint=touchReady?"Tap to listen":"Press BOOT";
  switch(view) {
    case View::Starting: title="Starting"; hint="Loading voice model"; break;
    case View::Paused: break;
    case View::Waiting: title="Waiting"; hint="Connect USB"; break;
    case View::Listening: title="Listening"; hint="Say Hey Monster"; accent=green; break;
    case View::Prompt: title="Yes?"; hint=""; accent=amber; break;
    case View::Command: title="Let's go!"; hint="Say it now"; accent=amber; break;
    case View::Sent: title="Weights"; hint="Returning to listening"; accent=blue; break;
    case View::Cancelled: title="Cancelled"; hint="Returning to listening"; break;
    case View::Fault: title="Fault"; hint="Check USB console"; accent=red; break;
  }
  frame->fillScreen(dark);
  drawKeys(view,accent,dark);
  // Reserve a 32-pixel strip on whichever edge has the buttons.
  const bool side=quarterTurns%2;
  const int cx=quarterTurns==1?136:quarterTurns==3?104:120;
  const int top=quarterTurns==0?32:0;
  const int w=side?194:226, height=side?182:150;
  const int cy=top+8+height/2;
  frame->fillRoundRect(cx-w/2,top+8,w,height,22,accent);
  const int iconY=cy-30;
  if (view==View::Sent) {
    label(title,cx,cy-21,&FreeSansBold18pt7b,dark);
    label("on/off",cx,cy+24,&FreeSansBold18pt7b,dark);
  } else if (view==View::Paused) {
    for (int dx : {-12,4}) frame->fillRoundRect(cx+dx,iconY-17,8,34,3,dark);
  } else {
    const int bars[]={9,20,33,17,40,28,14,23,9};
    for (int i=0;i<9;i++) frame->fillRoundRect(cx-51+12*i,iconY-bars[i]/2,6,bars[i],3,dark);
  }
  if (view!=View::Sent) label(title,cx,cy+30,&FreeSansBold18pt7b,dark);
  if (*hint) label(hint,cx,top+height+32,&FreeSans9pt7b,white);
  panel.drawRGBBitmap(0,0,frame->getBuffer(),240,240);
}
} // namespace waveshare
