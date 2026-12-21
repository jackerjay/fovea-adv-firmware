#pragma once
#ifdef ARDUINO
#include "CardCopy.hpp"
#include <atomic>
#include <driver/sdspi_host.h>
#include <driver/spi_master.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>

namespace dot::card {
struct Volume {
  sdmmc_card_t *card=nullptr;
  static constexpr auto bus=SPI2_HOST; // The Cardputer-Adv display uses SPI3.
  static constexpr const char *root="/advcard";
  Result mount(){
    if(card)return Busy;
    spi_bus_config_t cfg{};
    cfg.mosi_io_num=14;cfg.miso_io_num=39;cfg.sclk_io_num=40;
    cfg.quadwp_io_num=cfg.quadhd_io_num=-1;
    cfg.max_transfer_sz=4096;
    if(spi_bus_initialize(bus,&cfg,SPI_DMA_CH_AUTO)!=ESP_OK)return Busy;
    sdmmc_host_t host=SDSPI_HOST_DEFAULT();
    host.slot=bus;host.max_freq_khz=SDMMC_FREQ_DEFAULT;
    sdspi_device_config_t pins=SDSPI_DEVICE_CONFIG_DEFAULT();
    pins.host_id=bus;pins.gpio_cs=GPIO_NUM_12;
    esp_vfs_fat_mount_config_t options{};
    options.format_if_mount_failed=false;options.max_files=2;
    if(esp_vfs_fat_sdspi_mount(root,&host,&pins,&options,&card)==ESP_OK)return Ok;
    card=nullptr;
    return spi_bus_free(bus)==ESP_OK?NoCard:IO;
  }
  bool close(){
    if(!card)return true;
    bool ok=esp_vfs_fat_sdcard_unmount(root,card)==ESP_OK;
    card=nullptr;
    return spi_bus_free(bus)==ESP_OK&&ok;
  }
};

struct CardStorage {
  sdmmc_cid_t expected{};
  template<class Alive>
  Result store(const uint8_t *id,const uint8_t *data,size_t n,Alive alive){
    if(!alive())return Stale;
    Volume volume;
    Result result=volume.mount();
    if(result!=Ok)return result;
    const auto &cid=volume.card->cid;
    if(!data)expected=cid;
    if(!cid.serial)result=NoCard;
    else result=sameCard(cid,expected)?writeFile(volume.root,id,data,n,alive):Changed;
    return volume.close()?result:IO;
  }
};

// At most one command in flight. No mounting, FAT I/O or waiting under the
// radio mutex. The worker owns all payload memory and the card's identity.
struct CardTask {
  std::atomic<uint32_t> epoch{1};
  std::atomic<int> state{0}; // 0 ready, 1 worker owns buffers, 2 result
  TaskHandle_t worker=nullptr;
  uint8_t request[197]{},response[ackSize]{};
  size_t length=0;
  uint32_t ticket=0;
  void reset(){
    ++epoch;
    if(worker)xTaskNotifyGive(worker);
  }
  bool busy()const{return state.load()!=0;}
  std::atomic<bool> receiving{false}; // includes gaps between copy packets
  bool copying()const{return busy()||receiving.load();}
  static void run(void *ptr){
    auto &q=*static_cast<CardTask*>(ptr);
    Receiver<CardStorage> receiver;
    uint32_t current=0;
    for(;;){
      ulTaskNotifyTake(pdTRUE,receiver.body?pdMS_TO_TICKS(500):portMAX_DELAY);
      const bool submitted=q.state.load()==1;
      const uint32_t live=q.epoch.load();
      if(current!=live){receiver.reset();current=live;}
      receiver.expire(millis());
      if(!submitted){q.receiving=receiver.body!=nullptr;continue;}
      auto alive=[&](){return q.epoch.load()==current && q.ticket==current;};
      if(alive())receiver.receive(q.request,q.length,q.response,millis(),alive);
      q.receiving=receiver.body!=nullptr;
      wipe(q.request,sizeof(q.request));q.state=2;
    }
  }
  template<class Send>
  void poll(Send reply){
    if(state.load()!=2)return;
    const bool valid=ticket==epoch.load();
    state=0;
    if(valid)reply(response,ackSize);
  }
  template<class Send>
  void submit(const uint8_t *data,size_t n,bool allowed,Send reply){
    if(n<9||n>sizeof(request))return;
    if(data[0]==Close){reset();return;}
    if(allowed&&!worker){
      allowed=data[0]==Open && xTaskCreate(run,"adv-card",8192,this,1,&worker)==pdPASS;
    }
    if(!allowed||busy()){
      uint8_t err[ackSize]={data[0],Busy};memcpy(err+2,data+1,8);
      reply(err,sizeof(err));return;
    }
    memcpy(request,data,n);length=n;ticket=epoch.load();
    state=1;xTaskNotifyGive(worker);
  }
};
}
#endif
