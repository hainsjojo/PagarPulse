// ESP32 DevKit V1 + 1.8" ST7735S, 160 x 128 landscape
#include <SPI.h>
#include <Adafruit_ST7735.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "root.h"
#include "returnright.h"

// Apply a conservative SPI clock even during the controller's startup commands.
class TrackerLCD : public Adafruit_ST7735 {
public:
  using Adafruit_ST7735::Adafruit_ST7735;
  void begin(uint32_t) override { Adafruit_ST77xx::begin(2000000); }
};
TrackerLCD lcd(27,26,25); // CS DC RST. SCLK 18, MOSI 22
GFXcanvas16 frame(160,128);
Preferences prefs;
const char *stops[]={"05411","05419"};
const char *names[]={"Tg Pagar Plaza","The Amara"};

int64_t saved[2][2][2]={}, stamps[2]={};
bool errors[]={true,true};
const char *messages[]={"Connecting","Connecting"};
const char *routes[]={"80","145"};
const char *dest[]={"Sengkang","Toa Payoh","HarbourFront","Buona Vista"};
const uint16_t bg=0x0864, card=0x1107, ink=0xFFFF, muted=0xA5F9, mint=0x46F4, gold=0xFE68;
const uint8_t tabs[]={INITR_BLACKTAB,INITR_GREENTAB,INITR_REDTAB};
int panel=0;
bool configured=false;
uint32_t lastDraw=0;
const char *networkReason="Connecting";
struct Snapshot {
  int64_t times[2][2][2]={},when[2]={};
  bool bad[2]={true,true};
  const char *msg[2]={"Connecting","Connecting"};
  MachineData rr;
};
QueueHandle_t results;
int64_t arrival[2][2]={}, updated=0;
const char *reason="Connecting";

void label(int x,int y,const String &s,int size,uint16_t color){
  frame.setCursor(x,y); frame.setTextSize(size); frame.setTextColor(color); frame.print(s);
}
void show(){lcd.drawRGBBitmap(0,0,frame.getBuffer(),160,128);}
void initScreen(){
  delay(150); lcd.initR(tabs[panel]); lcd.setRotation(1);
  lcd.fillScreen(bg);
}
void header(){
  frame.fillScreen(bg);
  frame.fillRoundRect(4,3,15,14,3,mint);
  frame.fillRect(6,5,11,6,bg);
  frame.fillRect(6,13,3,2,bg); frame.fillRect(14,13,3,2,bg);
  label(24,7,"Bus tracker",1,ink);label(125,7,"WiFi",1,mint);
}
String eta(int64_t seconds){
  if(seconds < -59 || seconds> 99*60) return "--";
  if(seconds<60) return "Arr";
  return String((int)((seconds+59)/60));
}
void boardView(int64_t now,bool demo){
  frame.fillScreen(bg);
  const int sample[2][2][2]={{{180,780},{32,420}},{{240,960},{540,1140}}};
  bool online=WiFi.status()==WL_CONNECTED && now>=1700000000;
  String status=online?"LIVE":networkReason;
  for(int i=0;i<2;i++){
    int top=i*58;
    bool valid=demo || (online && !errors[i] && stamps[i]>0 && now>=stamps[i] && now-stamps[i]<90);
    bool live=online && !errors[i] && valid;
    if(!demo && !live && online)status="Check stop above";
    uint16_t accent=i?gold:mint;
    frame.fillRoundRect(0,top,160,11,2,accent);
    label(3,top+2,names[i],1,bg);
    label(91,top+2,"NEXT",1,bg);
    label(127,top+2,"THEN",1,bg);
    if(!demo && !live){
      const char *why=!online?networkReason:errors[i]?messages[i]:"Data stale";
      bool waiting=!strcmp(why,"Connecting")||!strcmp(why,"Syncing clock");
      frame.fillRoundRect(1,top+14,158,40,4,card);
      label(6,top+19,waiting?"LOADING":"NO DATA",2,waiting?gold:0xFAAA);
      label(6,top+37,why,1,ink);
      continue;
    }
    for(int r=0;r<2;r++){
      int y=top+12+r*23;
      if(!r)frame.fillRect(0,y,160,22,card);
      label(3,y,routes[r],2,accent);
      label(3,y+15,dest[i*2+r],1,muted);
      String values[2]={"--","--"};
      int k=0;
      for(int j=0;j<2;j++){
        int64_t secs=demo?sample[i][r][j]:saved[i][r][j]-now;
        if(valid && secs>=-59)values[k++]=eta(secs);
      }
      for(int j=0;j<2;j++){
        int x=(j?139:103)-6*(int)values[j].length()+1;
        label(x,y+4,values[j],2,j?muted:ink);
      }
    }
  }
  if(demo)label(4,119,"DEMO  Hold BOOT for WiFi",1,gold);
  else{
    label(3,119,status,1,status=="LIVE"?mint:gold);
    if(status.length()<10)label(79,119,"min",1,muted);
    if(now>1700000000){
      char clock[8];time_t t=now+28800;struct tm local;
      gmtime_r(&t,&local);strftime(clock,sizeof(clock),"%H:%M",&local);
      label(127,119,clock,1,ink);
    }
  }
  show();
}
void machineView(time_t now){
  frame.fillScreen(bg);
  frame.fillRoundRect(0,0,160,17,3,mint);
  label(4,2,"BCRS",2,bg);label(72,5,"Tanjong Pagar",1,bg);
  bool online=WiFi.status()==WL_CONNECTED && now>=1700000000;
  bool valid=online && !machines.failed && machines.checked && now>=machines.checked-10 && now-machines.checked<155;
  bool missing=false;
  for(int i=0;i<4;i++){
    int y=20+23*i;
    frame.fillRoundRect(0,y,160,21,3,card);
    String v=valid?machines.values[i]:"";
    if(v.isEmpty()){
      missing=true;
      v=valid?"MISSING":!online?"--":machines.failed?"FETCH FAIL":machines.checked?"STALE":"...";
    }
    if(v=="MAINTENANCE")v="MAINT";
    if(v.length()>11)v="UNKNOWN";
    uint16_t c=v=="RUNNING"?mint:v=="FULL"?gold:v=="UNKNOWN"?muted:0xFAAA;
    frame.fillRect(1,y+3,3,15,c);
    label(8,y+7,rrNames[i],1,ink);
    int w=6*v.length()+8;
    frame.fillRoundRect(156-w,y+3,w,15,3,c);
    label(160-w,y+7,v,1,bg);
  }
  String state=!online?networkReason:valid?(missing?"Missing status":"Checked"):machines.failed?"BCRS fetch failed":machines.checked?"BCRS data stale":"Checking...";
  label(4,117,state,1,valid&&!missing?mint:gold);
  if(valid){
    char stamp[8];time_t t=machines.checked+28800;struct tm sg;
    gmtime_r(&t,&sg);strftime(stamp,sizeof(stamp),"%H:%M",&sg);
    label(126,117,stamp,1,ink);
  }
  show();
}
void demoView(){boardView(0,true);}
void setupPage(const String &pass){
  header();label(6,25,"Wi-Fi setup",2,ink);
  label(6,48,"Join on phone",1,muted);
  label(6,60,"TgPagar-05411",1,mint);
  label(6,76,"Password",1,muted);label(6,87,pass,2,ink);
  label(6,112,"Open 192.168.4.1",1,gold);show();
}
void portal(){
  WiFi.mode(WIFI_STA);
  char pass[12];snprintf(pass,sizeof(pass),"%010u",(unsigned)esp_random());
  setupPage(pass);
  WiFiManager wm;wm.setDebugOutput(false);wm.setConfigPortalTimeout(240);wm.setConnectTimeout(18);
  const char *menu[]={"wifi","exit"};wm.setMenu(menu,2);
  if(wm.startConfigPortal("TgPagar-05411",pass)){
    prefs.putBool("set",true);
    Serial.println("WiFi saved");
  }
  ESP.restart();
}
int64_t parseTime(const char *s){
  if(!s || strlen(s)!=25 || strcmp(s+19,"+08:00"))return 0;
  struct tm ts={};
  char *end=strptime(s,"%Y-%m-%dT%H:%M:%S",&ts);
  if(end!=s+19)return 0;
  return (int64_t)mktime(&ts)-28800; // UTC system time
}
bool decode(const String &body,int64_t now){
  DynamicJsonDocument doc(12288);
  if(deserializeJson(doc,body) || !doc["services"].is<JsonArray>())return false;
  int64_t incoming[2][2]={};
  for(JsonObject service:doc["services"].as<JsonArray>()){
    for(int r=0;r<2;r++){
      if(strcmp(service["no"]|"",routes[r]))continue;
      incoming[r][0]=parseTime(service["next"]["time"]|"");
      incoming[r][1]=parseTime(service["next2"]["time"]|"");
      if(!incoming[r][1])incoming[r][1]=parseTime(service["subsequent"]["time"]|"");
    }
  }
  memcpy(arrival,incoming,sizeof(arrival));updated=now;
  return true;
}
bool fetch(int idx){
  String url=String("https://arrivelah2.busrouter.sg/?id=")+stops[idx];
  WiFiClientSecure tls;tls.setCACert(ROOT);tls.setHandshakeTimeout(8);
  HTTPClient http;http.useHTTP10(true);http.setConnectTimeout(6000);http.setTimeout(6000);
  reason="Bus fetch failed";
  if(!http.begin(tls,url))return false;
  const char *keys[]={"Date"};http.collectHeaders(keys,1);
  int status=http.GET();Serial.printf("HTTP %d\n",status);
  bool ok=false;
  if(status==200 && http.getSize()<10000){
    struct tm stamp={};String date=http.header("Date");
    time_t now=time(nullptr);
    if(strptime(date.c_str(),"%a, %d %b %Y %H:%M:%S GMT",&stamp) && llabs((int64_t)mktime(&stamp)-now)<75){
      String payload=http.getString();
      ok=decode(payload,now);
    }else reason="Check feed time";
  }
  http.end();return ok;
}

// USB bench tests are available only before provisioning. Never export portal screen.
void bench(){
  if(!Serial.available())return;
  String line=Serial.readStringUntil('\n');line.trim();
  if(line.startsWith("wifi ")){
    int sep=line.indexOf(' ',5);
    if(sep<6)return;
    WiFi.mode(WIFI_STA);WiFi.persistent(true);
    WiFi.begin(line.substring(5,sep).c_str(),line.substring(sep+1).c_str());
    for(int n=0;n<60 && WiFi.status()!=WL_CONNECTED;n++)delay(300);
    if(WiFi.status()!=WL_CONNECTED){Serial.printf("Join failed %d\n",WiFi.status());return;}
    prefs.putBool("set",true);Serial.println("Joined");delay(300);ESP.restart();
  }
  if(line=="demo"){demoView();Serial.println("DEMO");}
  if(line=="frame"){
    Serial.println("RGB565");
    Serial.write((uint8_t*)frame.getBuffer(),160*128*2);
  }
  if(line.startsWith("test ")){
    int64_t now=atoll(line.c_str()+5);
    int cut=line.indexOf(' ',5);
    if(now<1700000000 || cut<0 || !decode(line.substring(cut+1),now)){
      Serial.println("INVALID");return;
    }
    for(int r=0;r<2;r++)Serial.printf("%s: %s %s\n",routes[r],eta(arrival[r][0]-now).c_str(),eta(arrival[r][1]-now).c_str());
    memcpy(saved[0],arrival,sizeof(arrival));stamps[0]=now;boardView(now,false);Serial.println("BENCH");
    updated=0;memset(arrival,0,sizeof(arrival));
  }
}
// Poll separately so HTTPS requests cannot swallow a button press.
QueueHandle_t buttons;
void lightTask(void*){
  const uint8_t levels[]={255,128,51};
  int level=0, previous=-1;
  uint32_t active=millis(), down=0;
  bool woke=false, setupMode=false;
  for(;;){
    uint32_t now=millis();
    if(!digitalRead(0)){
      if(!down){
        down=now;
        woke=previous==0 || previous==20;
      }
      active=now;
    }else if(down){
      uint32_t held=now-down;
      down=0;
      if(held>=700){
        uint8_t action=held>=1600?2:1;
        setupMode=action==2;
        xQueueSend(buttons,&action,0);
      }else if(held>=35 && !woke)level=(level+1)%3;
    }
    uint32_t idle=now-active;
    int duty=setupMode?255:idle>=60000?0:idle>=30000?20:levels[level];
    if(duty!=previous){
      ledcWrite(0,duty);
      Serial.printf("D32 duty %u/255 at %lu ms\n",ledcRead(0),now);
      previous=duty;
    }
    vTaskDelay(pdMS_TO_TICKS(15));
  }
}
// Serialize TLS sessions to bound RAM. The display never waits for a fetch.
void networkTask(void*){
  Snapshot state;
  uint32_t bus=0,rr=0;
  for(;;){
    uint32_t ms=millis();
    if(WiFi.status()==WL_CONNECTED && time(nullptr)>1700000000){
      if(!bus || ms-bus>=30000){
        bus=ms;
        for(int i=0;i<2;i++){
          state.bad[i]=!fetch(i);state.msg[i]=reason;
          if(!state.bad[i]){
            memcpy(state.times[i],arrival,sizeof(arrival));state.when[i]=updated;
          }
        }
        xQueueOverwrite(results,&state);
      }
      if(!rr || ms-rr>=120000){
        rr=ms;MachineData fresh;
        if(rrFetch(fresh)){
          state.rr=fresh;
          Serial.printf("BCRS %s %s %s %s\n",fresh.values[0],fresh.values[1],fresh.values[2],fresh.values[3]);
        }else state.rr.failed=true;
        xQueueOverwrite(results,&state);
      }
    }
    delay(200);
  }
}
void setup(){
  Serial.begin(115200);Serial.setTimeout(1000);
  setenv("TZ","UTC0",1);tzset();
  pinMode(0,INPUT_PULLUP);
  prefs.begin("bus05411",false);configured=prefs.getBool("set",false);panel=prefs.getUChar("panel",0)%3;
  if(!frame.getBuffer()){Serial.println("Framebuffer allocation failed");while(true)delay(1000);}
  frame.setTextWrap(false);
  SPI.begin(18,-1,22,27);
  initScreen(); if(!configured)demoView();
  buttons=xQueueCreate(4,sizeof(uint8_t));
  ledcSetup(0,5000,8);
  ledcAttachPin(32,0);
  xTaskCreate(lightTask,"backlight",3072,nullptr,2,nullptr);
  Serial.printf("BUS05411 ready, panel %d, configured %d\n",panel,configured);

  if(configured){
    WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin();
    results=xQueueCreate(1,sizeof(Snapshot));
    xTaskCreate(networkTask,"feeds",16384,nullptr,1,nullptr);
    configTime(0,0,"pool.ntp.org","time.google.com","time.cloudflare.com");
  }
}
// USB-only diagnostic. Reboot to restore the normal hardware SPI bus.
void screenTest(){
  SPI.end();
  ledcWrite(0,255);
  for(int j=0;j<2;j++){
    Serial.printf("LCD test %c\n",'A'+j);
    Adafruit_ST7735 test(27,26,22,j?25:18,j?18:25);
    test.initR(INITR_BLACKTAB);
    test.setRotation(1);
    test.fillScreen(j?0x001F:0xF800);
    test.setTextSize(3);
    test.setTextColor(0xffff);
    test.setCursor(27,50);
    test.print(j?"TEST B":"TEST A");
    delay(5500);
  }
  ESP.restart();
}
// Read D21 with a spare jumper. Only internal weak pulls drive the five test lines.
void wireTest(){
  SPI.end();
  const int pins[]={27,26,25,22,18};
  const char *names[]={"CS","DC","RST","SDA","SCL"};
  for(int pin:pins)pinMode(pin,INPUT);
  pinMode(21,INPUT);
  Serial.println("PROBE D21 ready");
  uint32_t start=millis();
  int prev=-1,count=0;
  while(millis()-start<600000UL){
    int hit=-1;
    for(int n=0;n<5;n++){
      bool ok=true;
      for(int phase=0;phase<4;phase++){
        bool high=phase%2;
        pinMode(21,high?INPUT_PULLDOWN:INPUT_PULLUP);
        pinMode(pins[n],high?INPUT_PULLUP:INPUT_PULLDOWN);
        delayMicroseconds(100);
        pinMode(21,INPUT);
        delayMicroseconds(250);
        if(digitalRead(21)!=high || digitalRead(pins[n])!=high)ok=false;
      }
      pinMode(pins[n],INPUT);
      if(ok)hit=(hit==-1?n:-2);
    }
    if(hit!=prev){count=0;prev=hit;}
    if(++count==5 || count%50==0){
      if(hit>=0)Serial.printf("PROBE D%d %s\n",pins[hit],names[hit]);
      else Serial.println(hit==-1?"PROBE no match":"PROBE multiple");
    }
    if(Serial.available() && Serial.readStringUntil('\n')=="stop")break;
    delay(15);
  }
  ESP.restart();
}
void loop(){
  uint32_t ms=millis();
  uint8_t action;
  if(xQueueReceive(buttons,&action,0)){
    if(action==2)portal();
    panel=(panel+1)%3;prefs.putUChar("panel",panel);initScreen();
    if(!configured)demoView();
    lastDraw=0;
  }
  if(!configured){bench();delay(10);return;}
  static uint32_t retry=0,anchor=ms;
  static bool rrPage=false;
  if(WiFi.status()!=WL_CONNECTED){
    networkReason="WiFi offline";
    if(ms-retry>=20000){retry=ms;WiFi.reconnect();}
  }else networkReason=time(nullptr)<1700000000?"Syncing clock":"Connecting";
  Snapshot data;
  if(xQueueReceive(results,&data,0)){
    memcpy(saved,data.times,sizeof(saved));memcpy(stamps,data.when,sizeof(stamps));
    memcpy(errors,data.bad,sizeof(errors));memcpy(messages,data.msg,sizeof(messages));
    machines=data.rr;lastDraw=0;
  }
  if(ms-anchor>=5000){
    anchor=ms;rrPage=!rrPage;lastDraw=0;
    Serial.printf("Page %s %lu\n",rrPage?"BCRS":"bus",ms);
  }
  if(!lastDraw || ms-lastDraw>=1000){
    lastDraw=ms;
    if(rrPage)machineView(time(nullptr));else boardView(time(nullptr),false);
  }
  if(Serial.available()){
    String cmd=Serial.readStringUntil('\n');cmd.trim();
    if(cmd=="probe")wireTest();
    if(cmd=="lcdtest")screenTest();
    // Preview one fault frame without changing the stored results.
    if(cmd=="test-bus-error"){
      bool old=errors[0];const char *msg=messages[0];
      errors[0]=true;messages[0]="Bus fetch failed";boardView(time(nullptr),false);
      errors[0]=old;messages[0]=msg;lastDraw=0;
    }else if(cmd=="test-rr-error"){
      bool old=machines.failed;machines.failed=true;machineView(time(nullptr));
      machines.failed=old;lastDraw=0;
    }
    if(cmd=="frame" || cmd=="test-bus-error" || cmd=="test-rr-error"){
      Serial.println("RGB565");Serial.write((uint8_t*)frame.getBuffer(),40960);
    }
  }
  delay(10);
}
