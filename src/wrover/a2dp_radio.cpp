#include "wrover/a2dp_radio.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>

#include <esp32-hal-alloc-bt-classic-mem.h>
#include <esp32-hal-bt.h>
#include <esp_a2dp_api.h>
#include <esp_avrc_api.h>
#include <esp_bt_main.h>
#include <esp_gap_bt_api.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace wrover {

namespace {

using platform::RadioEvent;

constexpr std::size_t queued_events = 32;
constexpr TickType_t patience = pdMS_TO_TICKS(20);
constexpr std::uint8_t inquiry_units = 8;
constexpr std::uint8_t capabilities_label = 0;
constexpr std::uint8_t notification_label = 1;
constexpr std::uint8_t volume_label = 2;
constexpr std::size_t most_bonds = 16;

QueueHandle_t events = nullptr;
std::atomic<core::PcmBuffer*> pcm{nullptr};

struct RawAddress {
    explicit RawAddress(const platform::Address& address)
    {
        std::ranges::copy(address, std::begin(bytes));
    }

    esp_bd_addr_t bytes{};
};

void post(const RadioEvent& event, TickType_t wait = patience)
{
    if (events != nullptr) {
        xQueueSend(events, &event, wait);
    }
}

RadioEvent make(RadioEvent::Type type)
{
    RadioEvent event;
    event.type = type;
    return event;
}

RadioEvent make(RadioEvent::Type type, const std::uint8_t* address)
{
    RadioEvent event = make(type);
    std::copy_n(address, event.address.size(), event.address.begin());
    return event;
}

void set_name(RadioEvent& event, const std::uint8_t* text, std::size_t size)
{
    event.name.fill('\0');
    std::copy_n(text, std::min(size, event.name.size() - 1), event.name.begin());
}

void read_property(RadioEvent& event, const esp_bt_gap_dev_prop_t& property)
{
    if (property.type == ESP_BT_GAP_DEV_PROP_COD) {
        std::memcpy(&event.class_of_device, property.val, sizeof(event.class_of_device));
    }
    else if (property.type == ESP_BT_GAP_DEV_PROP_BDNAME) {
        const auto* text = static_cast<const std::uint8_t*>(property.val);
        set_name(event, text, strnlen(static_cast<const char*>(property.val), static_cast<std::size_t>(property.len)));
    }
    else if (property.type == ESP_BT_GAP_DEV_PROP_EIR && event.name.front() == '\0') {
        auto* eir = static_cast<std::uint8_t*>(property.val);
        std::uint8_t size = 0;
        const std::uint8_t* text = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &size);
        if (text == nullptr) {
            text = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &size);
        }
        if (text != nullptr) {
            set_name(event, text, size);
        }
    }
}

void on_gap(esp_bt_gap_cb_event_t type, esp_bt_gap_cb_param_t* param)
{
    switch (type) {
    case ESP_BT_GAP_DISC_RES_EVT: {
        RadioEvent event = make(RadioEvent::Type::Discovered, param->disc_res.bda);
        for (const esp_bt_gap_dev_prop_t& property : std::span{param->disc_res.prop, static_cast<std::size_t>(param->disc_res.num_prop)}) {
            read_property(event, property);
        }
        post(event, 0);
        break;
    }
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
        if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) {
            post(make(RadioEvent::Type::InquiryStopped));
        }
        break;
    case ESP_BT_GAP_READ_REMOTE_NAME_EVT: {
        RadioEvent event = make(RadioEvent::Type::Named, param->read_rmt_name.bda);
        if (param->read_rmt_name.stat == ESP_BT_STATUS_SUCCESS) {
            const std::uint8_t* text = param->read_rmt_name.rmt_name;
            set_name(event, text, static_cast<std::size_t>(std::find(text, text + ESP_BT_GAP_MAX_BDNAME_LEN, 0) - text));
        }
        post(event);
        break;
    }
    case ESP_BT_GAP_ACL_CONN_CMPL_STAT_EVT:
        if (param->acl_conn_cmpl_stat.stat == ESP_BT_STATUS_SUCCESS) {
            post(make(RadioEvent::Type::Called, param->acl_conn_cmpl_stat.bda));
        }
        break;
    case ESP_BT_GAP_CFM_REQ_EVT:
        post(make(RadioEvent::Type::ConfirmRequested, param->cfm_req.bda));
        break;
    case ESP_BT_GAP_PIN_REQ_EVT:
        post(make(RadioEvent::Type::PinRequested, param->pin_req.bda));
        break;
    default:
        break;
    }
}

platform::MediaCommand command_of(esp_a2d_media_ctrl_t control)
{
    if (control == ESP_A2D_MEDIA_CTRL_START) {
        return platform::MediaCommand::Start;
    }
    return control == ESP_A2D_MEDIA_CTRL_SUSPEND ? platform::MediaCommand::Suspend : platform::MediaCommand::Check;
}

void on_a2dp(esp_a2d_cb_event_t type, esp_a2d_cb_param_t* param)
{
    switch (type) {
    case ESP_A2D_PROF_STATE_EVT:
        if (param->a2d_prof_stat.init_state == ESP_A2D_INIT_SUCCESS) {
            post(make(RadioEvent::Type::Ready));
        }
        break;
    case ESP_A2D_CONNECTION_STATE_EVT:
        if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
            post(make(RadioEvent::Type::Linked, param->conn_stat.remote_bda));
        }
        else if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
            RadioEvent event = make(RadioEvent::Type::Unlinked, param->conn_stat.remote_bda);
            event.lost = param->conn_stat.disc_rsn == ESP_A2D_DISC_RSN_ABNORMAL;
            post(event);
        }
        break;
    case ESP_A2D_AUDIO_STATE_EVT:
        if (param->audio_stat.state == ESP_A2D_AUDIO_STATE_SUSPEND) {
            post(make(RadioEvent::Type::StreamStopped));
        }
        break;
    case ESP_A2D_MEDIA_CTRL_ACK_EVT: {
        RadioEvent event = make(RadioEvent::Type::MediaAcknowledged);
        event.command = command_of(param->media_ctrl_stat.cmd);
        event.ok = param->media_ctrl_stat.status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS;
        post(event);
        break;
    }
    default:
        break;
    }
}

std::int32_t on_samples(std::uint8_t* data, std::int32_t size)
{
    if (data == nullptr || size <= 0) {
        return 0;
    }
    const std::span<std::int16_t> samples{reinterpret_cast<std::int16_t*>(data), static_cast<std::size_t>(size) / sizeof(std::int16_t)};
    if (core::PcmBuffer* source = pcm.load()) {
        source->read(samples);
    }
    else {
        std::ranges::fill(samples, std::int16_t{0});
    }
    return size;
}

void watch_volume()
{
    esp_avrc_ct_send_register_notification_cmd(notification_label, ESP_AVRC_RN_VOLUME_CHANGE, 0);
}

void on_controller(esp_avrc_ct_cb_event_t type, esp_avrc_ct_cb_param_t* param)
{
    switch (type) {
    case ESP_AVRC_CT_CONNECTION_STATE_EVT:
        if (param->conn_stat.connected) {
            esp_avrc_ct_send_get_rn_capabilities_cmd(capabilities_label);
        }
        else {
            post(make(RadioEvent::Type::VolumeLost));
        }
        break;
    case ESP_AVRC_CT_GET_RN_CAPABILITIES_RSP_EVT:
        if (esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST, &param->get_rn_caps_rsp.evt_set, ESP_AVRC_RN_VOLUME_CHANGE)) {
            watch_volume();
            post(make(RadioEvent::Type::VolumeSupported));
        }
        break;
    case ESP_AVRC_CT_CHANGE_NOTIFY_EVT:
        if (param->change_ntf.event_id == ESP_AVRC_RN_VOLUME_CHANGE) {
            RadioEvent event = make(RadioEvent::Type::VolumeChanged);
            event.level = param->change_ntf.event_parameter.volume;
            post(event);
            watch_volume();
        }
        break;
    case ESP_AVRC_CT_SET_ABSOLUTE_VOLUME_RSP_EVT:
        post(make(RadioEvent::Type::VolumeConfirmed));
        break;
    default:
        break;
    }
}

std::optional<platform::RemoteButton> button_of(std::uint8_t key)
{
    switch (key) {
    case ESP_AVRC_PT_CMD_PLAY:
        return platform::RemoteButton::Play;
    case ESP_AVRC_PT_CMD_PAUSE:
    case ESP_AVRC_PT_CMD_STOP:
        return platform::RemoteButton::Pause;
    case ESP_AVRC_PT_CMD_FORWARD:
        return platform::RemoteButton::Next;
    case ESP_AVRC_PT_CMD_BACKWARD:
        return platform::RemoteButton::Previous;
    default:
        return std::nullopt;
    }
}

void accept_buttons()
{
    esp_avrc_psth_bit_mask_t allowed{};
    esp_avrc_tg_get_psth_cmd_filter(ESP_AVRC_PSTH_FILTER_ALLOWED_CMD, &allowed);
    esp_avrc_psth_bit_mask_t wanted{};
    constexpr std::array commands{ESP_AVRC_PT_CMD_PLAY, ESP_AVRC_PT_CMD_PAUSE, ESP_AVRC_PT_CMD_STOP, ESP_AVRC_PT_CMD_FORWARD, ESP_AVRC_PT_CMD_BACKWARD};
    for (const esp_avrc_pt_cmd_t command : commands) {
        if (esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST, &allowed, command)) {
            esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &wanted, command);
        }
    }
    esp_avrc_tg_set_psth_cmd_filter(ESP_AVRC_PSTH_FILTER_SUPPORTED_CMD, &wanted);
}

void on_target(esp_avrc_tg_cb_event_t type, esp_avrc_tg_cb_param_t* param)
{
    if (type == ESP_AVRC_TG_PROF_STATE_EVT && param->avrc_tg_init_stat.state == ESP_AVRC_INIT_SUCCESS) {
        accept_buttons();
    }
    if (type != ESP_AVRC_TG_PASSTHROUGH_CMD_EVT || param->psth_cmd.key_state != ESP_AVRC_PT_CMD_STATE_PRESSED) {
        return;
    }
    if (const std::optional<platform::RemoteButton> button = button_of(param->psth_cmd.key_code)) {
        RadioEvent event = make(RadioEvent::Type::Button);
        event.button = *button;
        post(event);
    }
}

bool start_stack(const char* device_name)
{
    if (!btStartMode(BT_MODE_CLASSIC_BT) || esp_bluedroid_init() != ESP_OK || esp_bluedroid_enable() != ESP_OK) {
        return false;
    }
    esp_bt_gap_set_device_name(device_name);
    esp_bt_gap_register_callback(on_gap);
    esp_bt_io_cap_t capability = ESP_BT_IO_CAP_NONE;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &capability, sizeof(capability));
    esp_bt_pin_code_t no_fixed_pin{};
    esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_VARIABLE, 0, no_fixed_pin);
    if (esp_avrc_ct_init() != ESP_OK || esp_avrc_ct_register_callback(on_controller) != ESP_OK) {
        return false;
    }
    if (esp_avrc_tg_init() != ESP_OK || esp_avrc_tg_register_callback(on_target) != ESP_OK) {
        return false;
    }
    return esp_a2d_register_callback(on_a2dp) == ESP_OK && esp_a2d_source_register_data_callback(on_samples) == ESP_OK && esp_a2d_source_init() == ESP_OK;
}

}

bool A2dpRadio::begin(const char* device_name, core::PcmBuffer& source)
{
    events = xQueueCreate(queued_events, sizeof(RadioEvent));
    pcm.store(&source);
    return events != nullptr && start_stack(device_name);
}

void A2dpRadio::end()
{
    pcm.store(nullptr);
    esp_bluedroid_disable();
    esp_bluedroid_deinit();
    btStop();
}

std::optional<platform::RadioEvent> A2dpRadio::next()
{
    RadioEvent event;
    if (events == nullptr || xQueueReceive(events, &event, 0) != pdTRUE) {
        return std::nullopt;
    }
    return event;
}

void A2dpRadio::start_inquiry()
{
    esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, inquiry_units, 0);
}

void A2dpRadio::cancel_inquiry()
{
    esp_bt_gap_cancel_discovery();
}

void A2dpRadio::request_name(const platform::Address& address)
{
    RawAddress raw{address};
    esp_bt_gap_read_remote_name(raw.bytes);
}

void A2dpRadio::accept_calls(bool accept)
{
    esp_bt_gap_set_scan_mode(accept ? ESP_BT_CONNECTABLE : ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
}

void A2dpRadio::connect(const platform::Address& address)
{
    RawAddress raw{address};
    esp_a2d_source_connect(raw.bytes);
}

void A2dpRadio::disconnect(const platform::Address& address)
{
    RawAddress raw{address};
    esp_a2d_source_disconnect(raw.bytes);
}

void A2dpRadio::forget(const platform::Address& address)
{
    RawAddress raw{address};
    esp_bt_gap_remove_bond_device(raw.bytes);
}

std::vector<platform::Address> A2dpRadio::bonded()
{
    std::array<esp_bd_addr_t, most_bonds> list{};
    int count = static_cast<int>(list.size());
    if (esp_bt_gap_get_bond_device_num() <= 0 || esp_bt_gap_get_bond_device_list(&count, list.data()) != ESP_OK) {
        return {};
    }
    std::vector<platform::Address> out(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < out.size(); ++i) {
        std::ranges::copy(list[i], out[i].begin());
    }
    return out;
}

void A2dpRadio::answer_confirm(const platform::Address& address, bool accept)
{
    RawAddress raw{address};
    esp_bt_gap_ssp_confirm_reply(raw.bytes, accept);
}

void A2dpRadio::answer_pin(const platform::Address& address, bool accept)
{
    RawAddress raw{address};
    esp_bt_pin_code_t pin{'0', '0', '0', '0'};
    esp_bt_gap_pin_reply(raw.bytes, accept, 4, pin);
}

void A2dpRadio::send(platform::MediaCommand command)
{
    switch (command) {
    case platform::MediaCommand::Check:
        esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
        break;
    case platform::MediaCommand::Start:
        esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
        break;
    case platform::MediaCommand::Suspend:
        esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
        break;
    }
}

void A2dpRadio::send_volume(std::uint8_t level)
{
    esp_avrc_ct_send_set_absolute_volume_cmd(volume_label, level);
}

}
