#include <Arduino.h>
#include <esp_a2dp_api.h>
#include <esp_avrc_api.h>
#include <esp_gap_bt_api.h>

#include <cstdint>
#include <span>
#include <string>

#include "wrover_debug/hooks.hpp"
#include "wrover_debug/report.hpp"

extern "C" decltype(esp_bt_gap_register_callback) __real_esp_bt_gap_register_callback, __wrap_esp_bt_gap_register_callback;
extern "C" decltype(esp_a2d_register_callback) __real_esp_a2d_register_callback, __wrap_esp_a2d_register_callback;
extern "C" decltype(esp_avrc_ct_register_callback) __real_esp_avrc_ct_register_callback, __wrap_esp_avrc_ct_register_callback;
extern "C" decltype(esp_avrc_tg_register_callback) __real_esp_avrc_tg_register_callback, __wrap_esp_avrc_tg_register_callback;
extern "C" decltype(esp_a2d_source_connect) __real_esp_a2d_source_connect, __wrap_esp_a2d_source_connect;
extern "C" decltype(esp_a2d_source_disconnect) __real_esp_a2d_source_disconnect, __wrap_esp_a2d_source_disconnect;
extern "C" decltype(esp_a2d_media_ctrl) __real_esp_a2d_media_ctrl, __wrap_esp_a2d_media_ctrl;
extern "C" decltype(esp_bt_gap_remove_bond_device) __real_esp_bt_gap_remove_bond_device, __wrap_esp_bt_gap_remove_bond_device;
extern "C" decltype(esp_bt_gap_start_discovery) __real_esp_bt_gap_start_discovery, __wrap_esp_bt_gap_start_discovery;
extern "C" decltype(esp_bt_gap_cancel_discovery) __real_esp_bt_gap_cancel_discovery, __wrap_esp_bt_gap_cancel_discovery;
extern "C" decltype(esp_bt_gap_read_remote_name) __real_esp_bt_gap_read_remote_name, __wrap_esp_bt_gap_read_remote_name;
extern "C" decltype(esp_bt_gap_set_scan_mode) __real_esp_bt_gap_set_scan_mode, __wrap_esp_bt_gap_set_scan_mode;
extern "C" decltype(esp_bt_gap_ssp_confirm_reply) __real_esp_bt_gap_ssp_confirm_reply, __wrap_esp_bt_gap_ssp_confirm_reply;
extern "C" decltype(esp_bt_gap_pin_reply) __real_esp_bt_gap_pin_reply, __wrap_esp_bt_gap_pin_reply;
extern "C" decltype(esp_avrc_ct_send_set_absolute_volume_cmd) __real_esp_avrc_ct_send_set_absolute_volume_cmd, __wrap_esp_avrc_ct_send_set_absolute_volume_cmd;
extern "C" decltype(esp_avrc_tg_set_psth_cmd_filter) __real_esp_avrc_tg_set_psth_cmd_filter, __wrap_esp_avrc_tg_set_psth_cmd_filter;

namespace wrover_debug {

namespace {

esp_bt_gap_cb_t player_gap = nullptr;
esp_a2d_cb_t player_a2dp = nullptr;
esp_avrc_ct_cb_t player_controller = nullptr;
esp_avrc_tg_cb_t player_target = nullptr;

void print_gap(esp_bt_gap_cb_event_t type, const esp_bt_gap_cb_param_t& param)
{
    switch (type) {
    case ESP_BT_GAP_AUTH_CMPL_EVT:
        Serial.printf("[bt] gap authentication %s status %d name %.*s\n", address_text(param.auth_cmpl.bda).c_str(),
            static_cast<int>(param.auth_cmpl.stat), ESP_BT_GAP_MAX_BDNAME_LEN, reinterpret_cast<const char*>(param.auth_cmpl.device_name));
        break;
    case ESP_BT_GAP_ACL_CONN_CMPL_STAT_EVT:
        Serial.printf("[bt] gap link up %s status %d\n", address_text(param.acl_conn_cmpl_stat.bda).c_str(), static_cast<int>(param.acl_conn_cmpl_stat.stat));
        break;
    case ESP_BT_GAP_ACL_DISCONN_CMPL_STAT_EVT:
        Serial.printf("[bt] gap link down %s reason %d\n", address_text(param.acl_disconn_cmpl_stat.bda).c_str(), static_cast<int>(param.acl_disconn_cmpl_stat.reason));
        break;
    case ESP_BT_GAP_DISC_RES_EVT:
        Serial.printf("[bt] gap found %s\n", address_text(param.disc_res.bda).c_str());
        break;
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
        Serial.printf("[bt] gap discovery %s\n", param.disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STARTED ? "started" : "stopped");
        break;
    case ESP_BT_GAP_CFM_REQ_EVT:
        Serial.printf("[bt] gap confirm request %s\n", address_text(param.cfm_req.bda).c_str());
        break;
    case ESP_BT_GAP_PIN_REQ_EVT:
        Serial.printf("[bt] gap pin request %s\n", address_text(param.pin_req.bda).c_str());
        break;
    default:
        Serial.printf("[bt] gap event %d\n", static_cast<int>(type));
        break;
    }
}

void print_a2dp(esp_a2d_cb_event_t type, const esp_a2d_cb_param_t& param)
{
    switch (type) {
    case ESP_A2D_CONNECTION_STATE_EVT:
        Serial.printf("[bt] a2dp connection %s state %d reason %d mtu %u\n", address_text(param.conn_stat.remote_bda).c_str(),
            static_cast<int>(param.conn_stat.state), static_cast<int>(param.conn_stat.disc_rsn), static_cast<unsigned>(param.conn_stat.audio_mtu));
        print_memory();
        break;
    case ESP_A2D_AUDIO_STATE_EVT:
        Serial.printf("[bt] a2dp audio state %d\n", static_cast<int>(param.audio_stat.state));
        break;
    case ESP_A2D_AUDIO_CFG_EVT: {
        const esp_a2d_cie_sbc_t& sbc = param.audio_cfg.mcc.cie.sbc_info;
        Serial.printf("[bt] a2dp codec type %u channels %u rate %u blocks %u subbands %u allocation %u bitpool %u..%u\n",
            static_cast<unsigned>(param.audio_cfg.mcc.type), static_cast<unsigned>(sbc.ch_mode), static_cast<unsigned>(sbc.samp_freq),
            static_cast<unsigned>(sbc.block_len), static_cast<unsigned>(sbc.num_subbands), static_cast<unsigned>(sbc.alloc_mthd),
            static_cast<unsigned>(sbc.min_bitpool), static_cast<unsigned>(sbc.max_bitpool));
        break;
    }
    case ESP_A2D_MEDIA_CTRL_ACK_EVT:
        Serial.printf("[bt] a2dp media ctrl %d ack %d\n", static_cast<int>(param.media_ctrl_stat.cmd), static_cast<int>(param.media_ctrl_stat.status));
        break;
    default:
        Serial.printf("[bt] a2dp event %d\n", static_cast<int>(type));
        break;
    }
}

void print_controller(esp_avrc_ct_cb_event_t type, const esp_avrc_ct_cb_param_t& param)
{
    switch (type) {
    case ESP_AVRC_CT_CONNECTION_STATE_EVT:
        Serial.printf("[bt] avrc controller connection %s connected %d\n", address_text(param.conn_stat.remote_bda).c_str(), static_cast<int>(param.conn_stat.connected));
        break;
    case ESP_AVRC_CT_GET_RN_CAPABILITIES_RSP_EVT:
        Serial.printf("[bt] avrc controller notifications offered 0x%04x\n", static_cast<unsigned>(param.get_rn_caps_rsp.evt_set.bits));
        break;
    case ESP_AVRC_CT_CHANGE_NOTIFY_EVT:
        if (param.change_ntf.event_id == ESP_AVRC_RN_VOLUME_CHANGE) {
            Serial.printf("[bt] avrc controller volume changed %u\n", static_cast<unsigned>(param.change_ntf.event_parameter.volume));
        }
        else {
            Serial.printf("[bt] avrc controller notification %u\n", static_cast<unsigned>(param.change_ntf.event_id));
        }
        break;
    case ESP_AVRC_CT_SET_ABSOLUTE_VOLUME_RSP_EVT:
        Serial.printf("[bt] avrc controller volume reply %u\n", static_cast<unsigned>(param.set_volume_rsp.volume));
        break;
    default:
        Serial.printf("[bt] avrc controller event %d\n", static_cast<int>(type));
        break;
    }
}

void print_target(esp_avrc_tg_cb_event_t type, const esp_avrc_tg_cb_param_t& param)
{
    switch (type) {
    case ESP_AVRC_TG_CONNECTION_STATE_EVT:
        Serial.printf("[bt] avrc target connection %s connected %d\n", address_text(param.conn_stat.remote_bda).c_str(), static_cast<int>(param.conn_stat.connected));
        break;
    case ESP_AVRC_TG_PASSTHROUGH_CMD_EVT:
        Serial.printf("[bt] avrc target passthrough key 0x%02x state %u\n", static_cast<unsigned>(param.psth_cmd.key_code), static_cast<unsigned>(param.psth_cmd.key_state));
        break;
    default:
        Serial.printf("[bt] avrc target event %d\n", static_cast<int>(type));
        break;
    }
}

void on_gap(esp_bt_gap_cb_event_t type, esp_bt_gap_cb_param_t* param)
{
    print_gap(type, *param);
    player_gap(type, param);
}

void on_a2dp(esp_a2d_cb_event_t type, esp_a2d_cb_param_t* param)
{
    print_a2dp(type, *param);
    player_a2dp(type, param);
}

void on_controller(esp_avrc_ct_cb_event_t type, esp_avrc_ct_cb_param_t* param)
{
    print_controller(type, *param);
    player_controller(type, param);
}

void on_target(esp_avrc_tg_cb_event_t type, esp_avrc_tg_cb_param_t* param)
{
    print_target(type, *param);
    player_target(type, param);
}

[[nodiscard]] std::string peer_text(const std::uint8_t* address)
{
    return address_text(std::span<const std::uint8_t, 6>{address, 6});
}

esp_err_t print_command(const std::string& command, esp_err_t result)
{
    Serial.printf("[bt] command %s -> %d\n", command.c_str(), static_cast<int>(result));
    return result;
}

}

}

extern "C" esp_err_t __wrap_esp_bt_gap_register_callback(esp_bt_gap_cb_t callback)
{
    wrover_debug::player_gap = callback;
    return __real_esp_bt_gap_register_callback(wrover_debug::on_gap);
}

extern "C" esp_err_t __wrap_esp_a2d_register_callback(esp_a2d_cb_t callback)
{
    wrover_debug::player_a2dp = callback;
    return __real_esp_a2d_register_callback(wrover_debug::on_a2dp);
}

extern "C" esp_err_t __wrap_esp_avrc_ct_register_callback(esp_avrc_ct_cb_t callback)
{
    wrover_debug::player_controller = callback;
    return __real_esp_avrc_ct_register_callback(wrover_debug::on_controller);
}

extern "C" esp_err_t __wrap_esp_avrc_tg_register_callback(esp_avrc_tg_cb_t callback)
{
    wrover_debug::player_target = callback;
    return __real_esp_avrc_tg_register_callback(wrover_debug::on_target);
}

extern "C" esp_err_t __wrap_esp_a2d_source_connect(esp_bd_addr_t remote_bda)
{
    const std::string command = "connect " + wrover_debug::peer_text(remote_bda);
    return wrover_debug::print_command(command, __real_esp_a2d_source_connect(remote_bda));
}

extern "C" esp_err_t __wrap_esp_a2d_source_disconnect(esp_bd_addr_t remote_bda)
{
    const std::string command = "disconnect " + wrover_debug::peer_text(remote_bda);
    return wrover_debug::print_command(command, __real_esp_a2d_source_disconnect(remote_bda));
}

extern "C" esp_err_t __wrap_esp_a2d_media_ctrl(esp_a2d_media_ctrl_t ctrl)
{
    const std::string command = wrover_debug::formatted("media %d", static_cast<int>(ctrl));
    return wrover_debug::print_command(command, __real_esp_a2d_media_ctrl(ctrl));
}

extern "C" esp_err_t __wrap_esp_bt_gap_remove_bond_device(esp_bd_addr_t bd_addr)
{
    const std::string command = "forget " + wrover_debug::peer_text(bd_addr);
    return wrover_debug::print_command(command, __real_esp_bt_gap_remove_bond_device(bd_addr));
}

extern "C" esp_err_t __wrap_esp_bt_gap_start_discovery(esp_bt_inq_mode_t mode, std::uint8_t inq_len, std::uint8_t num_rsps)
{
    const std::string command = wrover_debug::formatted("scan start, mode %d length %u, %d bonds",
        static_cast<int>(mode), static_cast<unsigned>(inq_len), esp_bt_gap_get_bond_device_num());
    return wrover_debug::print_command(command, __real_esp_bt_gap_start_discovery(mode, inq_len, num_rsps));
}

extern "C" esp_err_t __wrap_esp_bt_gap_cancel_discovery()
{
    return wrover_debug::print_command("scan cancel", __real_esp_bt_gap_cancel_discovery());
}

extern "C" esp_err_t __wrap_esp_bt_gap_read_remote_name(esp_bd_addr_t remote_bda)
{
    const std::string command = "read name " + wrover_debug::peer_text(remote_bda);
    return wrover_debug::print_command(command, __real_esp_bt_gap_read_remote_name(remote_bda));
}

extern "C" esp_err_t __wrap_esp_bt_gap_set_scan_mode(esp_bt_connection_mode_t c_mode, esp_bt_discovery_mode_t d_mode)
{
    const std::string command = wrover_debug::formatted("scan mode connectable %d discoverable %d", static_cast<int>(c_mode), static_cast<int>(d_mode));
    return wrover_debug::print_command(command, __real_esp_bt_gap_set_scan_mode(c_mode, d_mode));
}

extern "C" esp_err_t __wrap_esp_bt_gap_ssp_confirm_reply(esp_bd_addr_t bd_addr, bool accept)
{
    const std::string command = "confirm reply " + wrover_debug::peer_text(bd_addr)
        + wrover_debug::formatted(" accept %d", static_cast<int>(accept));
    return wrover_debug::print_command(command, __real_esp_bt_gap_ssp_confirm_reply(bd_addr, accept));
}

extern "C" esp_err_t __wrap_esp_bt_gap_pin_reply(esp_bd_addr_t bd_addr, bool accept, std::uint8_t pin_code_len, esp_bt_pin_code_t pin_code)
{
    const std::string command = "pin reply " + wrover_debug::peer_text(bd_addr)
        + wrover_debug::formatted(" accept %d", static_cast<int>(accept));
    return wrover_debug::print_command(command, __real_esp_bt_gap_pin_reply(bd_addr, accept, pin_code_len, pin_code));
}

extern "C" esp_err_t __wrap_esp_avrc_ct_send_set_absolute_volume_cmd(std::uint8_t tl, std::uint8_t volume)
{
    const std::string command = wrover_debug::formatted("volume %u", static_cast<unsigned>(volume));
    return wrover_debug::print_command(command, __real_esp_avrc_ct_send_set_absolute_volume_cmd(tl, volume));
}

extern "C" esp_err_t __wrap_esp_avrc_tg_set_psth_cmd_filter(esp_avrc_psth_filter_t filter, const esp_avrc_psth_bit_mask_t* cmd_set)
{
    std::string command = wrover_debug::formatted("passthrough filter %d mask", static_cast<int>(filter));
    for (const std::uint16_t word : cmd_set->bits) {
        command += wrover_debug::formatted(" %04x", static_cast<unsigned>(word));
    }
    return wrover_debug::print_command(command, __real_esp_avrc_tg_set_psth_cmd_filter(filter, cmd_set));
}
