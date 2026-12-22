#pragma once

#include <cstdint>
#include <string>

#include "sable_engine.h"

namespace sable {

class SyncScheduler {
 public:
  void setBleState(bool connected, uint16_t att_mtu);
  void setSppState(bool connected) { spp_connected_ = connected; }
  void setWifiState(bool tcp_client_connected, const std::string& local_ip);

  uint16_t attMtu() const { return att_mtu_; }
  const std::string& localIp() const { return local_ip_; }

  // Fastest link that is up: Wi-Fi, then SPP, then BLE
  sable_transport_t selectBestTransport() const;

  // SPP or BLE, whichever is up; NONE without Bluetooth
  sable_transport_t selectBluetoothTransport() const;

  // True if a Bluetooth link is up and the phone has an IP address to offer
  bool canOfferWifiHandoff() const;

 private:
  bool ble_connected_ = false;
  uint16_t att_mtu_ = 23;
  bool spp_connected_ = false;
  bool wifi_tcp_connected_ = false;
  std::string local_ip_;
};

}  // namespace sable
