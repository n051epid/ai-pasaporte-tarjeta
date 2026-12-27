#pragma once
#include <cerrno>
namespace passport {
constexpr unsigned networkAttempts=3;
// ESP-IDF error values from esp_tls_errors.h and esp_http_client.h.
inline bool retryNetwork(unsigned attempt,int result,int tls,int flags,int socket,int http){
    // 4xx 是业务拒绝（401/403 凭证、402 券不足、409 冲突、429 体力不足/冷却中）：
    // 重试同一个请求不会改变结果，只会被限流更狠并让页面卡住几秒，立即返回交给调用方给出准确提示。
    if(attempt>=networkAttempts||flags||result==0x101||(http>=400&&http<500))return false;
    return (http>=500&&http<600)||tls==0x8001||tls==0x8004||tls==0x8006||
        result==0x7007||result==0x7008||socket==ECONNRESET||socket==ETIMEDOUT||socket==ECONNREFUSED||socket==EHOSTUNREACH;
}
constexpr unsigned weatherRefreshSeconds(bool known){return known?600:30;}
}
