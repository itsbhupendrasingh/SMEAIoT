#pragma once

// ISRG Root X1: the Let's Encrypt root our server certs chain to. Pinning it lets
// the device confirm it's really talking to our server. Defined in SMECerts.cpp.
extern const char SME_ROOT_CA_PEM[];
