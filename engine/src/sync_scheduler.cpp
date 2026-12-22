#include "sync_scheduler.hpp"

namespace sable {

void SyncScheduler::setBleState(bool connected, uint16_t att_mtu) {
  ble_connected_ = connected;
  att_mtu_ = (att_mtu >= 23) ? att_mtu : 23;
}

void SyncScheduler::setWifiState(bool tcp_client_connected, const std::string& local_ip) {
  wifi_tcp_connected_ = tcp_client_connected;
  local_ip_ = local_ip;
}

sable_transport_t SyncScheduler::selectBestTransport() const {
  return wifi_tcp_connected_ ? SABLE_TRANSPORT_WIFI : selectBluetoothTransport();
}

sable_transport_t SyncScheduler::selectBluetoothTransport() const {
  if (spp_connected_) return SABLE_TRANSPORT_SPP;
  if (ble_connected_) return SABLE_TRANSPORT_BLE;
  return SABLE_TRANSPORT_NONE;
}

bool SyncScheduler::canOfferWifiHandoff() const {
  return selectBluetoothTransport() != SABLE_TRANSPORT_NONE && !local_ip_.empty() && local_ip_ != "127.0.0.1";
}

}  // namespace sable
