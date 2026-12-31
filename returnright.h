#pragma once
#include "rr_root.h"

// ReturnRight public map, following cheeaun/returnright-data's fetch_locations.mjs.
static const int rrIds[]={1184,3446,2755,1175};
static const char *rrNames[]={"FairPrice","Plaza Blk 4","Blk 6 Market","Donki 100AM"};
struct MachineData {
  char values[4][16]={};
  time_t checked=0;
  bool failed=false;
};
static MachineData machines;

// HTTPClient removes chunk framing. Keep just one JSON object from data[] at a time.
class LocationSink : public Stream {
  char row[3072];
  size_t used=0;
  int depth=0;
  bool array=false,quoted=false,escape=false;
  MachineData &out;
  void record(){
    if(used>=sizeof(row))return;
    row[used]=0;
    StaticJsonDocument<256> filter,doc;
    filter["id"]=true;filter["status"]=true;
    if(deserializeJson(doc,row,DeserializationOption::Filter(filter)))return;
    for(int i=0;i<4;i++){
      if(doc["id"].as<int>()!=rrIds[i])continue;
      const char *s=doc["status"]|"";
      if(strlen(s)>0 && strlen(s)<sizeof(out.values[i]))
        strcpy(out.values[i],s);
    }
  }
public:
  bool done=false;
  int found()const{
    int n=0;for(auto &v:out.values)if(v[0])n++;return n;
  }
  explicit LocationSink(MachineData &d):out(d){}
  int available()override{return 0;}
  int read()override{return -1;}
  int peek()override{return -1;}
  void flush()override{}
  size_t write(uint8_t c)override{
    if(done)return 1;
    if(!array){array=c=='[';return 1;}
    if(!depth){
      if(c==']'){done=true;return 1;}
      if(c!='{')return 1;
      used=0;
    }
    if(used<sizeof(row))row[used++]=c;
    if(escape)escape=false;
    else if(quoted && c=='\\')escape=true;
    else if(c=='"')quoted=!quoted;
    else if(!quoted){
      if(c=='{')depth++;
      if(c=='}' && --depth==0)record();
    }
    return 1;
  }
  size_t write(const uint8_t *buf,size_t n)override{
    for(size_t i=0;i<n;i++)write(buf[i]);
    return n;
  }
};

static bool rrRequest(String &token,MachineData &data){
  bool first=token.isEmpty();
  WiFiClientSecure tls;tls.setCACert(RR_ROOT);tls.setHandshakeTimeout(8);
  HTTPClient h;h.setConnectTimeout(6000);h.setTimeout(9000);h.setReuse(false);
  String url="https://returnright.sg/px-api/locations";
  if(first)url+="/access-token";
  if(!h.begin(tls,url))return false;
  h.setUserAgent("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36");
  h.addHeader("Accept","application/json, text/plain, */*");
  h.addHeader("x-bcrs-client","web");
  h.addHeader("Origin","https://returnright.sg");
  h.addHeader("Referer","https://returnright.sg/px/");
  if(!first)h.addHeader("x-bcrs-map-token",token);
  const char *keys[]={"Date"};h.collectHeaders(keys,1);
  int code=h.GET();
  Serial.printf("BCRS %s HTTP %d\n",first?"token":"list",code);
  bool ok=false;
  if(code==200 && first && h.getSize()<2048){
    StaticJsonDocument<1024> doc;
    if(!deserializeJson(doc,h.getString()))token=doc["data"]["token"]|"";
    ok=!token.isEmpty();
  }else if(code==200 && !first){
    LocationSink sink(data);
    struct tm stamp={};
    if(strptime(h.header("Date").c_str(),"%a, %d %b %Y %H:%M:%S GMT",&stamp)){
      data.checked=mktime(&stamp);
      ok=h.writeToStream(&sink)>0 && sink.done && sink.found()>0 &&
         llabs((int64_t)time(nullptr)-data.checked)<120;
    }
  }
  h.end();return ok;
}
static bool rrFetch(MachineData &data){
  String token;
  return rrRequest(token,data) && rrRequest(token,data);
}
