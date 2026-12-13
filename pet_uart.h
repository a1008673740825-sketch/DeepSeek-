#pragma once
#include <string>
#include <cstdint>
#include <atomic>
#include "driver/uart.h"
#include "mcp_server.h"
#include "esp_log.h"

namespace pet {
inline int ActionByte(const std::string& name) {
    static const struct {const char* name; int code;} commands[] = {
        {"摇摆",0x37},{"左右摇摆",0x37},{"打招呼",0x43},{"抬脚",0x43},{"抬抬脚",0x43},
        {"开灯",0x44},{"关灯",0x45},{"站立",0x31},{"蹲下",0x30},{"趴下",0x32},
        {"伸懒腰",0x48},{"拉伸腿",0x49}
    };
    for (auto& item : commands) if (name == item.name) return item.code;
    return -1;
}
inline bool Exchange(uint8_t data, uint8_t expected) {
    if (uart_flush_input(UART_NUM_1) != ESP_OK) return false;
    if (uart_write_bytes(UART_NUM_1, &data, 1) != 1 ||
        uart_wait_tx_done(UART_NUM_1, pdMS_TO_TICKS(150)) != ESP_OK) return false;
    uint8_t reply = 0;
    int count = uart_read_bytes(UART_NUM_1, &reply, 1, pdMS_TO_TICKS(300));
    ESP_LOGI("PetUART", "TX8=%02X RX10=%d expected=%02X",
             static_cast<unsigned>(data), count == 1 ? static_cast<int>(reply) : -1,
             static_cast<unsigned>(expected));
    return count == 1 && reply == expected;
}
inline std::string Send(const std::string& name) {
    const int code = name == "连接检测" ? 0xF0 : ActionByte(name);
    if (code < 0) return "动作不支持，未发送";
    static std::atomic_flag busy = ATOMIC_FLAG_INIT;
    if (busy.test_and_set()) return "正在等待回执，未重复发送";
    struct Release {
        std::atomic_flag& flag;
        ~Release() { flag.clear(); }
    } release{busy};
    if (!Exchange(0xF0, 0xA5)) return "桌宠握手失败，未发送动作，请检查固件及串口";
    if (code == 0xF0) return "桌宠双向握手成功";
    if (!Exchange(static_cast<uint8_t>(code), static_cast<uint8_t>(code ^ 0x80)))
        return "动作回执未确认，可能已经执行，请勿自动重试";
    return "控制板已接收" + std::string(code == 0x43 ? "打招呼" : name) + "，实际动作未确认";
}
}

inline void RegisterPetUart() {
    uart_config_t cfg{};
    cfg.baud_rate = 9600;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    if (uart_is_driver_installed(UART_NUM_1) ||
        uart_driver_install(UART_NUM_1, 512, 0, 0, nullptr, 0) != ESP_OK) {
        ESP_LOGE("PetUART", "UART1 unavailable");
        return;
    }
    if (uart_param_config(UART_NUM_1, &cfg) != ESP_OK ||
        uart_set_pin(UART_NUM_1, 8, 10, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
        uart_driver_delete(UART_NUM_1);
        ESP_LOGE("PetUART", "TX8 RX10 configuration failed");
        return;
    }
    // Diagnostic only. No motion is requested during startup.
    if (pet::Exchange(0xF0, 0xA5)) {
        ESP_LOGI("PetUART", "STM32 handshake OK");
    } else {
        ESP_LOGE("PetUART", "STM32 not ready, will check again on request");
    }
    McpServer::GetInstance().AddTool("self.pet.action",
        "用户明确要求桌宠做动作时调用一次。action 只填连接检测、摇摆、打招呼、开灯、关灯、站立、蹲下、趴下、伸懒腰、拉伸腿。左右摇摆用摇摆，抬脚用打招呼代替。不能确认实物动作，不自动重试。",
        PropertyList({Property("action", kPropertyTypeString)}),
        [](const PropertyList& args) -> ReturnValue {
            return pet::Send(args["action"].value<std::string>());
        });
    ESP_LOGI("PetUART", "self.pet.action ready, TX GPIO8 RX GPIO10 9600 8N1");
}