#include "App.h"
#include "SharedI2c.h"
#ifdef HOSYOND
// Both S3 variants render only into PSRAM. Never call renderer.init().
TFT_eSPI renderer;
TFT_eSprite screen(&renderer);
#include <driver/spi_master.h>
spi_device_handle_t bus;
static DMA_ATTR uint8_t block[320*2*12];
// Map the existing portrait canvas to the physical panel, no full framebuffer copy.
static void copyPhysicalStrip(int y){
  const auto* frame=static_cast<const uint16_t*>(screen.getPointer());
  if(displayOrientation==0){memcpy(block,frame+y*320,sizeof block);return;}
  auto* dst=reinterpret_cast<uint16_t*>(block);
  for(int row=0; row<12; ++row)for(int x=0; x<320; ++x){
    auto pt=DisplayOrientation::fromPhysical(x,y+row,displayOrientation);
    dst[row*320+x]=(pt.x>=0&&pt.y>=0&&pt.x<320&&pt.y<480)?frame[pt.y*320+pt.x]:0;
  }
}

#ifdef PANEL35
#include "PanelInit.h"
void send(uint8_t reg, size_t count, bool pixels=false) {
  spi_transaction_ext_t tx{};
  tx.command_bits=8;
  tx.address_bits=24;
  tx.base.flags=SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
  if(pixels) tx.base.flags|=SPI_TRANS_MODE_QIO;
  tx.base.cmd=pixels?0x32:0x02;
  tx.base.addr=uint32_t(reg)<<8;
  tx.base.length=count*8;
  tx.base.tx_buffer=count?block:nullptr;
  ESP_ERROR_CHECK(spi_device_polling_transmit(bus,&tx.base));
}

// Update aligned strips without a second framebuffer. Each transfer fits block.
void prepareStrip(int y) {
  // Existing logical canvas remains 320 x 480.
  uint8_t window[]={uint8_t(y>>8),uint8_t(y),uint8_t((y+11)>>8),uint8_t(y+11)};
  memcpy(block,window,4);
  send(0x2b,4);
  send(0x2c,0);
  copyPhysicalStrip(y);
}

static void strip(int y){
  prepareStrip(y);
  send(0x3c,sizeof block,true);
}

void startPanel() {
  pinMode(PIN_TFT_BL,OUTPUT);
  digitalWrite(PIN_TFT_BL,LOW);

  spi_bus_config_t pins{};
  pins.sclk_io_num=12;
  pins.data0_io_num=11;
  pins.data1_io_num=13;
  pins.data2_io_num=14;
  pins.data3_io_num=9;
  pins.max_transfer_sz=sizeof block;
  pins.flags=SPICOMMON_BUSFLAG_MASTER|SPICOMMON_BUSFLAG_QUAD;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&pins,SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev{};
  dev.spics_io_num=10;
  dev.clock_speed_hz=40000000;
  dev.flags=SPI_DEVICE_HALFDUPLEX;
  dev.queue_size=1;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&dev,&bus));
  delay(150);
  for(auto &entry:panelInit) {
    memcpy(block,entry.data,entry.size);
    send(entry.reg,entry.size);
    if(entry.waitMs) delay(entry.waitMs);
  }
}
#else
// ST7796S: Daten aus internem DMA-Speicher senden, CS pro Befehl halten.
static void transmit(const uint8_t *bytes,size_t size){
  spi_transaction_t tx{};
  tx.length=size*8;
  if(size<=4){
    tx.flags=SPI_TRANS_USE_TXDATA;
    memcpy(tx.tx_data,bytes,size);
  }else{
    if(bytes!=block)memcpy(block,bytes,size);
    tx.tx_buffer=block;
  }
  ESP_ERROR_CHECK(spi_device_polling_transmit(bus,&tx));
}
void lcdCommand(uint8_t command,const uint8_t *data,size_t length){
  digitalWrite(PIN_TFT_CS,LOW);
  digitalWrite(PIN_TFT_DC,LOW);
  transmit(&command,1);
  if(length){
    digitalWrite(PIN_TFT_DC,HIGH);
    while(length){
      size_t n=min(length,sizeof block);
      transmit(data,n);
      data+=n;
      length-=n;
    }
  }
  digitalWrite(PIN_TFT_CS,HIGH);
}
static void strip(int y){
  const uint8_t rows[]={uint8_t(y>>8),uint8_t(y),uint8_t((y+11)>>8),uint8_t(y+11)};
  lcdCommand(0x2B,rows,sizeof rows);
  copyPhysicalStrip(y);
  lcdCommand(0x2C,block,sizeof block);
}
void startPanel(){
  pinMode(PIN_TFT_CS,OUTPUT);
  digitalWrite(PIN_TFT_CS,HIGH);
  pinMode(PIN_TFT_DC,OUTPUT);
  digitalWrite(PIN_TFT_DC,HIGH);
  spi_bus_config_t pins{};
  pins.sclk_io_num=TFT_SCLK;
  pins.mosi_io_num=TFT_MOSI;
  pins.miso_io_num=pins.quadwp_io_num=pins.quadhd_io_num=-1;
  pins.max_transfer_sz=sizeof block;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&pins,SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev{};
  dev.spics_io_num=-1;
  dev.clock_speed_hz=SPI_FREQUENCY;
  dev.queue_size=1;
  dev.flags=SPI_DEVICE_HALFDUPLEX;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST,&dev,&bus));
  lcdCommand(0x01);
  delay(150);
  // ES3C40P IPS: https://www.lcdwiki.com/res/ES3C40P/ST7796_Init.txt
  // Die bereits funktionierende Ausrichtung und BGR-Reihenfolge bleiben erhalten.
  auto reg=[](uint8_t cmd,std::initializer_list<uint8_t> data){
    lcdCommand(cmd,data.begin(),data.size());
  };
  reg(0xF0,{0xC3});
  reg(0xF0,{0x96});
  reg(0x36,{0x48});
  reg(0x3A,{0x05}); // RGB565 auf SPI
  reg(0xB0,{0x80});
  reg(0xB6,{0x00,0x02});
  reg(0xB5,{0x02,0x03,0x00,0x04});
  reg(0xB1,{0x80,0x10});
  reg(0xB4,{0x00});
  reg(0xB7,{0xC6});
  reg(0xC5,{0x1C});
  reg(0xE4,{0x31});
  reg(0xE8,{0x40,0x8A,0x00,0x00,0x29,0x19,0xA5,0x33});
  reg(0xC2,{0xA7});
  reg(0xE0,{0xF0,9,0x13,0x12,0x12,0x2B,0x3C,0x44,0x4B,0x1B,0x18,0x17,0x1D,0x21});
  reg(0xE1,{0xF0,9,0x13,0x0C,0x0D,0x27,0x3B,0x44,0x4D,0x0B,0x17,0x17,0x1D,0x21});
  lcdCommand(0x21); // INVON: IPS-Panel
  reg(0xF0,{0x3C});
  reg(0xF0,{0x69});
  lcdCommand(0x13);
  lcdCommand(0x11);
  delay(120);
  lcdCommand(0x29);
  const uint8_t columns[]={0,0,1,63};
  lcdCommand(0x2A,columns,sizeof columns);
}
#endif

bool makeFrame(){
  if(!psramFound() || !screen.createSprite(320,480)) {
    debugPrintln("[LCD] PSRAM oder Bildspeicher fehlt - N16R8 pruefen");
    return false;
  }
  screen.setTextDatum(TL_DATUM);
  return true;
}


// Beim Start synchron zeichnen. Danach zwischen kurzen SPI-Paketen
// Touch abfragen. Neue Bilder ersetzen ausstehende Streifen direkt im Sprite.
namespace {
bool interactive=false;
uint64_t pending=0;
int cursor=0;
}
// Dirty strips only. No second framebuffer or full-screen comparison.
void startPanelUpdates(){interactive=true;}
static uint32_t lastPoll=0,maxGap=0,framesDone=0,stripsDone=0,reportAt=0;
static uint32_t actionAt=0,maxResponse=0;
void recordTouchAction(){actionAt=micros();}
void recordTouchPoll(){
  uint32_t now=micros();
  if(lastPoll)maxGap=max(maxGap,uint32_t(now-lastPoll));
  lastPoll=now;
}
bool panelPending(){return pending!=0;}
bool panelRowsPending(int top,int bottom){
  if(DisplayOrientation::landscape(displayOrientation))return pending!=0;
  if(displayOrientation==2){int t=top;top=480-bottom;bottom=480-t;}
  top=max(0,top);bottom=min(480,bottom);
  for(int row=top/12;row<(bottom+11)/12;row++)
    if(pending&(1ULL<<row))return true;
  return false;
}
void updateRows(int top,int bottom){
  if(displayOrientation==2){int t=top;top=480-bottom;bottom=480-t;}
  if(DisplayOrientation::landscape(displayOrientation)){top=0;bottom=480;}
  top=max(0,top);bottom=min(480,bottom);
  if(top>=bottom)return;
  if(!interactive){for(int y=(top/12)*12;y<bottom;y+=12)strip(y);return;}
  for(int y=top/12;y<(bottom+11)/12;y++)pending|=1ULL<<y;
}
void servicePanel(){
  if(!pending)actionAt=0;
  uint32_t now=millis();
  if(!reportAt)reportAt=now;
  uint32_t elapsed=now-reportAt;
  if(elapsed>=5000){
    debugPrintf("[LCD] %.1f Updates/s, %.1f Vollbilder/s (Datenmenge), Touch-Abstand max. %.1f ms, Reaktion max. %.1f ms\n",
                framesDone*1000.f/elapsed,stripsDone*25.f/elapsed,maxGap/1000.f,maxResponse/1000.f);
    maxResponse=maxGap=framesDone=stripsDone=0;
    reportAt=now;
  }
  const uint32_t start=micros();
  while(pending){
    uint64_t bit=1ULL<<cursor;
    if(pending&bit){
      strip(cursor*12);
      if(actionAt){
        uint32_t response=micros()-actionAt;
        maxResponse=max(maxResponse,response);
        actionAt=0;
      }
      ++stripsDone;
      pending&=~bit;
      if(!pending)++framesDone;
    }
    cursor=(cursor+1)%40;
    if(uint32_t(micros()-start)>=4500)break;
  }
}
void flushReadings(bool clockChanged,bool roll){
  if(clockChanged)updateRows(12,36);
  updateRows(80,134);
  if(roll)updateRows(270,297);
}
void flushPanel(){
  if(interactive)updateRows(0,480);
  else for(int y=0;y<480;y+=12)strip(y);
}
namespace {
uint8_t touchAddr=0,contacts=0;
bool touchReady=false;
uint32_t lastProbe=0;

bool readReg(uint8_t addr,uint16_t reg,uint8_t* data,size_t n) {
  SharedI2c busGuard;
  Wire.beginTransmission(addr);
  if(addr==0x55)Wire.write(uint8_t(reg>>8));
  Wire.write(uint8_t(reg));
  if(Wire.endTransmission(false)!=0 || Wire.requestFrom(addr,n)!=n)return false;
  for(size_t i=0;i<n;++i)data[i]=Wire.read();
  return true;
}

void initTouch(bool reset=false){

  pinMode(PIN_TOUCH_IRQ,INPUT_PULLUP);
  if(reset){
    pinMode(TOUCH_RST_PIN,OUTPUT);
    digitalWrite(TOUCH_RST_PIN,LOW);delay(100);
    digitalWrite(TOUCH_RST_PIN,HIGH);delay(250);
  }
  contacts=0;touchAddr=0;
  uint8_t count=0,chip=0;
  if(readReg(0x55,0x09,&count,1)){
    touchAddr=0x55;
    contacts=count>=1 && count<=5?count:5;
  }else if(readReg(0x38,0xa3,&chip,1) && chip!=0xff && chip!=0){
    touchAddr=0x38;contacts=2;
  }
  touchReady=touchAddr!=0;
  lastProbe=millis();
  Serial.printf("[Touch] Adresse 0x%02X, Kontakte %u, ID 0x%02X\n",touchAddr,contacts,chip);
}

// Return -1 on bus error, 0 on release, 1 for a contact, 2 for multitouch.
int sample(int &x,int &y){
  if(touchAddr==0x38){
    uint8_t b[5];
    if(!readReg(0x38,2,b,sizeof b))return -1;
    int count=b[0]&15;
    if(count!=1)return count?2:0;
    x=((b[1]&15)<<8)|b[2];y=((b[3]&15)<<8)|b[4];
    return 1;
  }
  uint8_t info=0,points[35];
  if(!readReg(0x55,0x10,&info,1))return -1;
  if(!(info&8))return 0;
  if(!readReg(0x55,0x14,points,contacts*7))return -1;
  int count=0;
  for(unsigned i=0;i<contacts;i++){
    const uint8_t *b=points+i*7;
    if(!(b[0]&0x80))continue;
    x=((b[0]&63)<<8)|b[1];y=(b[2]<<8)|b[3];
    ++count;
  }
  return count;
}


}
bool startTouch(){
  initTouch(true);
  return touchReady;
}
TouchContact readContact(uint16_t &x,uint16_t &y){
  static TouchFilter filter;
  static uint8_t failures=0;
  static uint16_t lastX=0,lastY=0;
  x=lastX;y=lastY;
  if(!touchReady){
    if(millis()-lastProbe>=1500)initTouch();
    if(!touchReady)return filter.update(TouchReading::BusError,millis());
  }
  int a=0,b=0;
  const int n=sample(a,b);
  TouchReading reading=TouchReading::Idle;
  if(n<0){
    reading=TouchReading::BusError;
    if(++failures>=4){touchReady=false;lastProbe=millis();failures=0;}
  }else{
    failures=0;
    if(n==1 && a>=0 && a<320 && b>=0 && b<480){
      reading=TouchReading::Single;
      x=lastX=a;y=lastY=b;
    }else if(n!=0)reading=TouchReading::Invalid;
  }
  return filter.update(reading,millis());
}
#endif
