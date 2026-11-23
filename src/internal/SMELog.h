#pragma once

#include "../SMEConfig.h"

// Thin logging shim. Everything compiles out when SME_DEBUG is 0, so a release
// build carries no string tables and spends no time on Serial.

#if SME_DEBUG
  #define SME_LOG(x)    Serial.println(x)
  #define SME_LOGF(...) Serial.printf(__VA_ARGS__)
  #define SME_TAG(x)    do { Serial.print(F("[SME] ")); Serial.println(x); } while (0)
#else
  #define SME_LOG(x)
  #define SME_LOGF(...)
  #define SME_TAG(x)
#endif
