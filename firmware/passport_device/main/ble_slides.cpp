#include "ble_slides.hpp"
#include "board.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include <cstring>
extern "C" {
#include "host/ble_hs.h"
}
namespace passport {
BleSlides slidesBle;
namespace {
enum Attribute : uintptr_t { Info=1, Map, Control, Input, Reference, Pnp, Battery };
// Keyboard, report ID 1: modifiers, reserved, six keys. No LED output report.
const uint8_t reportMap[]={
    0x05,1,0x09,6,0xa1,1,0x85,1,0x05,7,0x19,0xe0,0x29,0xe7,0x15,0,0x25,1,
    0x75,1,0x95,8,0x81,2,0x95,1,0x75,8,0x81,1,0x95,6,0x75,8,0x15,0,
    0x25,0x65,0x05,7,0x19,0,0x29,0x65,0x81,0,0xc0};
// US keyboard HID usage for printable ASCII 32..126: {modifiers, usage}, {0,0} = unsupported.
constexpr uint8_t kAsciiHid[95][2]={
    {0,0x2c},{0x02,0x1e},{0x02,0x34},{0x02,0x20},{0x02,0x21},{0x02,0x22},{0x02,0x23},{0,0x34},
    {0x02,0x26},{0x02,0x27},{0x02,0x25},{0x02,0x2e},{0,0x36},{0,0x2d},{0,0x37},{0,0x38},
    {0,0x27},{0,0x1e},{0,0x1f},{0,0x20},{0,0x21},{0,0x22},{0,0x23},{0,0x24},
    {0,0x25},{0,0x26},{0x02,0x33},{0,0x33},{0x02,0x36},{0,0x2e},{0x02,0x37},{0x02,0x38},
    {0x02,0x1f},{0x02,0x04},{0x02,0x05},{0x02,0x06},{0x02,0x07},{0x02,0x08},{0x02,0x09},{0x02,0x0a},
    {0x02,0x0b},{0x02,0x0c},{0x02,0x0d},{0x02,0x0e},{0x02,0x0f},{0x02,0x10},{0x02,0x11},{0x02,0x12},
    {0x02,0x13},{0x02,0x14},{0x02,0x15},{0x02,0x16},{0x02,0x17},{0x02,0x18},{0x02,0x19},{0x02,0x1a},
    {0x02,0x1b},{0x02,0x1c},{0x02,0x1d},{0,0x2f},{0,0x31},{0,0x30},{0x02,0x2f},{0x02,0x2d},
    {0,0x35},{0,0x04},{0,0x05},{0,0x06},{0,0x07},{0,0x08},{0,0x09},{0,0x0a},
    {0,0x0b},{0,0x0c},{0,0x0d},{0,0x0e},{0,0x0f},{0,0x10},{0,0x11},{0,0x12},
    {0,0x13},{0,0x14},{0,0x15},{0,0x16},{0,0x17},{0,0x18},{0,0x19},{0,0x1a},
    {0,0x1b},{0,0x1c},{0,0x1d},{0x02,0x2f},{0x02,0x31},{0x02,0x30},{0x02,0x35}
};
}
int BleSlides::access(uint16_t,uint16_t,ble_gatt_access_ctxt* context,void* argument){
    const auto append=[&](const void* data,uint16_t size){return os_mbuf_append(context->om,data,size)?BLE_ATT_ERR_INSUFFICIENT_RES:0;};
    switch(reinterpret_cast<uintptr_t>(argument)){
    case Info:{const uint8_t value[]={0x11,1,0,2};return append(value,4);}  // HID 1.11, normally connectable
    case Map:return append(reportMap,sizeof(reportMap));
    case Control:return 0;  // Suspend / exit suspend: nothing to do.
    case Input:{const uint8_t value[8]{};return append(value,8);}
    case Reference:{const uint8_t value[]={1,1};return append(value,2);}  // report ID 1, input
    case Pnp:{const uint8_t value[]={2,0xc0,0x16,0xdf,0x05,0,1};return append(value,7);}  // USB IDs 16C0:05DF, v1.0
    case Battery:{const auto battery=board::battery();const uint8_t level=battery.known?battery.percent:100;return append(&level,1);}
    default:return BLE_ATT_ERR_UNLIKELY;
    }
}
const ble_gatt_svc_def* BleSlides::services(){
    static const ble_uuid16_t hid=BLE_UUID16_INIT(0x1812),info=BLE_UUID16_INIT(0x2a4a),map=BLE_UUID16_INIT(0x2a4b),control=BLE_UUID16_INIT(0x2a4c),
        input=BLE_UUID16_INIT(0x2a4d),reference=BLE_UUID16_INIT(0x2908),dis=BLE_UUID16_INIT(0x180a),pnp=BLE_UUID16_INIT(0x2a50),
        bas=BLE_UUID16_INIT(0x180f),level=BLE_UUID16_INIT(0x2a19);
    static ble_gatt_dsc_def refs[2]{};static ble_gatt_chr_def hidChars[5]{},disChars[2]{},basChars[2]{};static ble_gatt_svc_def defs[4]{};
    const auto chr=[](ble_gatt_chr_def& c,const ble_uuid16_t& uuid,Attribute a,ble_gatt_chr_flags flags){c.uuid=&uuid.u;c.access_cb=access;c.arg=reinterpret_cast<void*>(a);c.flags=flags;};
    refs[0].uuid=&reference.u;refs[0].att_flags=BLE_ATT_F_READ;refs[0].access_cb=access;refs[0].arg=reinterpret_cast<void*>(Reference);
    chr(hidChars[0],info,Info,BLE_GATT_CHR_F_READ);chr(hidChars[1],map,Map,BLE_GATT_CHR_F_READ);chr(hidChars[2],control,Control,BLE_GATT_CHR_F_WRITE_NO_RSP);
    chr(hidChars[3],input,Input,BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_READ_ENC|BLE_GATT_CHR_F_NOTIFY);hidChars[3].descriptors=refs;hidChars[3].val_handle=&inputHandle_;
    chr(disChars[0],pnp,Pnp,BLE_GATT_CHR_F_READ);chr(basChars[0],level,Battery,BLE_GATT_CHR_F_READ);
    const ble_uuid16_t* ids[]={&hid,&dis,&bas};const ble_gatt_chr_def* chars[]={hidChars,disChars,basChars};
    for(unsigned i=0;i<3;++i){defs[i].type=BLE_GATT_SVC_TYPE_PRIMARY;defs[i].uuid=&ids[i]->u;defs[i].characteristics=chars[i];}
    return defs;
}
bool BleSlides::report(uint8_t modifiers,uint8_t key){
    const uint8_t data[8]={modifiers,0,key,0,0,0,0,0};
    for(unsigned attempt=0;attempt<10;++attempt){
        if(!ready())return false;
        auto* buffer=ble_hs_mbuf_from_flat(data,sizeof(data));
        if(buffer&&!ble_gatts_notify_custom(connection_,inputHandle_,buffer))return true;
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    return false;
}
bool BleSlides::tap(uint8_t modifiers,uint8_t key,uint16_t holdMs){
    // macOS drops shortcut taps much shorter than ~100 ms; always send the release.
    const bool pressed=report(modifiers,key);
    vTaskDelay(pdMS_TO_TICKS(holdMs));
    const bool released=report(0,0);
    if(pressed&&released)++sent;else ++failed;
    return pressed&&released;
}
bool BleSlides::lockScreen(){
    // Windows first: Win+L locks immediately and Winlogon swallows the next chord.
    // macOS then gets Ctrl+Cmd+Q (its Cmd+L is a harmless app shortcut before locking).
    const bool win=tap(Gui,L);
    vTaskDelay(pdMS_TO_TICKS(40));
    const bool mac=tap(Ctrl|Gui,Q);
    return win&&mac;
}
bool BleSlides::savePassword(const char* password){
    if(!password)return false;
    const size_t length=strlen(password);
    if(length>kMaxPassword)return false;
    for(size_t i=0;i<length;++i){
        const unsigned char c=static_cast<unsigned char>(password[i]);
        if(c<32||c>126||!kAsciiHid[c-32][1])return false;
    }
    nvs_handle_t handle;
    if(nvs_open("pass_lkr",NVS_READWRITE,&handle)!=ESP_OK)return false;
    esp_err_t rc=length?nvs_set_str(handle,"pw",password):nvs_erase_key(handle,"pw");
    if(rc==ESP_OK)rc=nvs_commit(handle);
    nvs_close(handle);
    return rc==ESP_OK;
}
bool BleSlides::hasPassword(){
    nvs_handle_t handle;
    if(nvs_open("pass_lkr",NVS_READONLY,&handle)!=ESP_OK)return false;
    size_t length=0;
    const esp_err_t rc=nvs_get_str(handle,"pw",nullptr,&length);
    nvs_close(handle);
    return rc==ESP_OK&&length>1;
}
bool BleSlides::unlock(){
    char password[kMaxPassword+1]{};
    size_t length=sizeof(password);
    nvs_handle_t handle;
    if(nvs_open("pass_lkr",NVS_READONLY,&handle)!=ESP_OK)return false;
    const esp_err_t rc=nvs_get_str(handle,"pw",password,&length);
    nvs_close(handle);
    if(rc!=ESP_OK||length<=1||length>sizeof(password)){memset(password,0,sizeof(password));return false;}
    bool ok=ready();
    for(size_t i=0;ok&&i<length-1;++i){
        const unsigned char c=static_cast<unsigned char>(password[i]);
        if(c<32||c>126||!kAsciiHid[c-32][1]){ok=false;break;}
        ok=tap(kAsciiHid[c-32][0],kAsciiHid[c-32][1],45);
        vTaskDelay(pdMS_TO_TICKS(15));
    }
    if(ok)ok=tap(0,Return,60);
    memset(password,0,sizeof(password));
    return ok;
}
}
