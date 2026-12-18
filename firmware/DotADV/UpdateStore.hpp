#pragma once
#if __has_include(<ReleasePublic.hpp>)
#include <ReleasePublic.hpp>
#endif
#if defined(FOVEA_OTA_KEY) && defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE)
#include <esp_ota_ops.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include "Upgrade.hpp"

extern "C" bool verifyRollbackLater(){return true;}

namespace dot {
struct UpdateStore {
  const esp_partition_t *target=nullptr;
  esp_ota_handle_t handle=0;
  mbedtls_sha256_context hash{};
  uint8_t block[4096];
  bool check(const uint8_t *head){
    constexpr uint8_t pub[]=FOVEA_OTA_KEY;
    const auto *current=esp_ota_get_running_partition();
    const auto *boot=esp_ota_get_boot_partition();
    if(!current||!boot||boot->address!=current->address||current->size!=0x330000)return false;
    target=esp_ota_get_next_update_partition(current);
    if(!target||target->size!=0x330000||
       !((current->address==0x10000&&target->address==0x340000)||
         (current->address==0x340000&&target->address==0x10000)))return false;
    if(head[51]||head[52]<8||head[52]>72)return false;
    for(int i=53+head[52];i<128;i++)if(head[i])return false;
    uint8_t digest[32];
    mbedtls_pk_context key;mbedtls_pk_init(&key);
    bool ok=mbedtls_sha256(head,52,digest,0)==0&&
        mbedtls_pk_parse_public_key(&key,pub,sizeof(pub))==0&&
        mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,digest,sizeof(digest),head+53,head[52])==0;
    mbedtls_pk_free(&key);
    return ok;
  }
  bool begin(uint32_t){
    // Erase one sector at a time so heartbeats and the LCD continue to run.
    return esp_ota_begin(target,OTA_WITH_SEQUENTIAL_WRITES,&handle)==ESP_OK;
  }
  bool write(const uint8_t *bytes,size_t n){return esp_ota_write(handle,bytes,n)==ESP_OK;}
  bool finish(){
    auto h=handle;handle=0;
    if(esp_ota_end(h)!=ESP_OK)return false;
    mbedtls_sha256_init(&hash);return mbedtls_sha256_starts(&hash,0)==0;
  }
  bool read(uint32_t off,uint32_t n){
    return esp_partition_read(target,off,block,n)==ESP_OK&&mbedtls_sha256_update(&hash,block,n)==0;
  }
  bool commit(const uint8_t *expected){
    uint8_t actual[32];
    bool ok=mbedtls_sha256_finish(&hash,actual)==0&&memcmp(expected,actual,32)==0;
    mbedtls_sha256_free(&hash);
    return ok&&esp_ota_set_boot_partition(target)==ESP_OK;
  }
  void abort(){
    if(handle)esp_ota_abort(handle);
    handle=0;mbedtls_sha256_free(&hash);
  }
  void restart(){esp_restart();}
};
inline Upgrade<UpdateStore> update;
// Only publish the running slot for a recognized, stable 8 MB layout.
// A selected boot partition alone does not prove which image is running.
inline uint8_t runningSlotFlags(){
  const auto *p=esp_ota_get_running_partition();
  const auto *boot=esp_ota_get_boot_partition();
  if(!p||!boot||p->address!=boot->address||p->size!=0x330000)return 0;
  if(p->address==0x10000&&p->subtype==ESP_PARTITION_SUBTYPE_APP_OTA_0)return 8;
  if(p->address==0x340000&&p->subtype==ESP_PARTITION_SUBTYPE_APP_OTA_1)return 16;
  return 0;
}
inline bool needsBootCheck(){
  auto p=esp_ota_get_running_partition();esp_ota_img_states_t state;
  return p&&esp_ota_get_state_partition(p,&state)==ESP_OK&&state==ESP_OTA_IMG_PENDING_VERIFY;
}
}
#define FOVEA_DIRECT 1
#endif
