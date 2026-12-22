#ifndef SABLE_IPC_HPP
#define SABLE_IPC_HPP

#include <QtGlobal>

// The UI and the headless service are separate processes. They exchange
// short text datagrams on the loopback interface.
//
// UI to service:  HELLO | CONNECT:<mac or empty> | SYNC_NOW | TEST_NOTIF:<text>
// Service to UI:  HEALTH_UPDATED | STATUS:<ble>:<spp>:<wifi>:<ip>:<detail>
const quint16 kServiceIpcPort = 47894;
const quint16 kUiIpcPort = 47895;

#endif
