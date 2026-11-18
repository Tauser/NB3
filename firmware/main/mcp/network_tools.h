#ifndef NB3_NETWORK_TOOLS_H
#define NB3_NETWORK_TOOLS_H

#include "behavior/net_diag.h"

// Registers the read-only MCP tool that explains the network: Wi-Fi signal,
// the last disconnect and why, and the last probe of the servers. It never
// waits for the probe; a call starts a fresh one when the last is old.
void RegisterNetworkTools(NetDiag& net);

#endif  // NB3_NETWORK_TOOLS_H
