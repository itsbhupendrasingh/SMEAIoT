#pragma once

#include <Arduino.h>
#include <time.h>
#include <sys/time.h>
#include <string.h>
#include <stdlib.h>
#include "SMETls.h"   // sme_set_timeout_ms()

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ESP32)
  #include <WiFi.h>
#endif

// Bootstrap the device clock from an HTTP "Date:" header fetched over PLAIN http
// (port 80) against our own backend.
//
// Why this exists: TLS certificate validation needs a real clock, but fetching
// time over HTTPS needs a clock first (chicken-and-egg), and NTP (UDP 123) is
// routinely slow or firewalled on office / school / hotel / captive networks —
// which is exactly where a device otherwise hangs forever in "time: syncing".
// A plain-HTTP round trip has neither problem: it rides TCP/80 like any web
// request and every HTTP response (even a 301 redirect to https) carries a Date
// header.
//
// Is an unauthenticated time source safe? Yes. The clock only gates the
// certificate validity WINDOW; the real server authentication is still the
// pinned-cert TLS handshake, which an attacker cannot forge by skewing the clock.
// Setting a plausible wrong time inside the cert window buys an attacker nothing.
// This is the same fallback AWS IoT / embedded TLS stacks use when SNTP is down.

// days_from_civil (Howard Hinnant): civil date -> days since 1970-01-01, no libc.
inline long sme_days_from_civil(long y, unsigned m, unsigned d) {
  y -= (m <= 2);
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153u * (m > 2 ? m - 3u : m + 9u) + 2u) / 5u + d - 1u;
  unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097L + (long)doe - 719468L;
}

// Parse an RFC 7231 date ("Sun, 06 Nov 1994 08:49:37 GMT") to unix epoch, or 0.
inline uint32_t sme_parse_http_date(const char* s) {
  while (*s && (*s < '0' || *s > '9')) s++;      // skip day-name to first digit
  if (!*s) return 0;
  int day = atoi(s);
  while (*s && *s != ' ') s++;                    // past the day number
  if (*s) s++;

  static const char* MON = "JanFebMarAprMayJunJulAugSepOctNovDec";
  if (!s[0] || !s[1] || !s[2]) return 0;
  int month = 0;
  for (int i = 0; i < 12; i++)
    if (MON[i*3]==s[0] && MON[i*3+1]==s[1] && MON[i*3+2]==s[2]) { month = i + 1; break; }
  if (month == 0) return 0;
  s += 3; if (*s) s++;                            // past "Mon "

  int year = atoi(s);
  while (*s && *s != ' ') s++;
  if (*s) s++;

  int hh = atoi(s);
  const char* c = strchr(s, ':'); if (!c) return 0; c++;
  int mm = atoi(c);
  c = strchr(c, ':'); if (!c) return 0; c++;
  int ss = atoi(c);

  if (year < 2020 || day < 1 || day > 31 || hh > 23 || mm > 59 || ss > 60) return 0;
  long days = sme_days_from_civil(year, (unsigned)month, (unsigned)day);
  long long epoch = (long long)days * 86400LL + (long long)hh*3600 + (long long)mm*60 + ss;
  if (epoch < 1700000000LL) return 0;            // sanity: must be past ~2023
  return (uint32_t)epoch;
}

// Pull the host out of "https://host[:port]/path".
inline bool sme_host_from_url(const char* url, char* out, size_t cap) {
  const char* p = strstr(url, "://");
  p = p ? p + 3 : url;
  size_t i = 0;
  while (p[i] && p[i] != '/' && p[i] != ':' && i < cap - 1) { out[i] = p[i]; i++; }
  out[i] = '\0';
  return i > 0;
}

// Plain-HTTP (port 80) HEAD to <host>, read the Date header -> epoch, or 0.
// Bounded: a single short-timeout round trip, only used while the clock is unset.
inline uint32_t sme_fetch_http_time(const char* baseUrl) {
  char host[80];
  if (!sme_host_from_url(baseUrl, host, sizeof(host))) return 0;

  WiFiClient client;
  sme_set_timeout_ms(client, 3000);   // 3 s on every board (NuttyFi32 core 2.x counts seconds)
  if (!client.connect(host, 80)) { client.stop(); return 0; }

  client.print(F("HEAD / HTTP/1.1\r\nHost: "));
  client.print(host);
  client.print(F("\r\nUser-Agent: SMEIoT\r\nConnection: close\r\n\r\n"));

  uint32_t epoch = 0;
  unsigned long deadline = millis() + 3500;
  while ((client.connected() || client.available()) && (long)(deadline - millis()) > 0) {
    String line = client.readStringUntil('\n');
    if (line.length() == 0) break;
    if (line.startsWith("Date:") || line.startsWith("date:")) {
      epoch = sme_parse_http_date(line.c_str() + 5);
      break;
    }
    if (line.length() <= 1) break;               // blank line = end of headers
  }
  client.stop();
  return epoch;
}

// Set the system clock (UTC) from an epoch. Returns false if the epoch is bogus.
inline bool sme_set_clock(uint32_t epoch) {
  if (epoch < 1700000000UL) return false;
  struct timeval tv;
  tv.tv_sec  = (time_t)epoch;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  return true;
}
