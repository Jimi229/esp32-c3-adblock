// ESP32 AdBlock — DNS sinkhole + web dashboard for the ESP32-C3 / classic ESP32 (no PSRAM).
// Blocklist = sorted 40-bit FNV-1a hashes in flash, binary-searched.
// Dashboard at http://c3adblock.local : per-client stats, system info,
// ban clients, add custom block domains. All control state persisted to flash.

#include <Arduino.h>
#include <WiFiUdp.h>
#include <LittleFS.h>
#include <WiFiClientSecure.h>  // https fetch
#include <ArduinoOTA.h>        // network firmware flashing (pio run over wifi)
#include <DNSServer.h>         // captive-portal catch-all DNS
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>        // remote blocklist fetch
#include <HTTPUpdate.h>        // remote firmware update
#include <ESPmDNS.h>
#include <Update.h>            // firmware OTA
#include <esp_ota_ops.h>       // running OTA partition label
#include <Preferences.h>       // NVS store for provisioned WiFi creds
#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "secrets.h"   // WIFI_SSID / WIFI_PASS — used only as a FALLBACK if no creds
                       // have been provisioned via the captive portal (copy secrets.example.h)

// Build version: CI writes src/version.h; local builds fall back to "dev".
#if __has_include("version.h")
#include "version.h"
#endif
#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif
#ifndef FW_BUILD
#define FW_BUILD __DATE__ " " __TIME__
#endif

// ---- config ----
#ifndef UPSTREAM_IP
#define UPSTREAM_IP 9, 9, 9, 9                    // Quad9
#endif
#ifndef UPSTREAM_PORT
#define UPSTREAM_PORT 53
#endif
static const IPAddress UPSTREAM(UPSTREAM_IP);   // compile-time fallback
static IPAddress upstreamDns;          // runtime upstream, see upstreamApply()
static const uint16_t DNS_PORT = 53;
static const char* BLOCKLIST_PATH = "/blocklist.bin";
static const int HASH_BYTES = 5;
static const uint64_t HASH_MASK = (1ULL << (HASH_BYTES * 8)) - 1;
#ifndef INDEX_ENTRIES
#define INDEX_ENTRIES 4096   // 20 KB first-level flash index
#endif
#ifndef CACHE_SIZE
#define CACHE_SIZE 256       // must be power of 2
#endif
#ifndef MAX_RANGE
#define MAX_RANGE 256        // max hashes per index bucket
#endif

// ---- globals ----
WiFiUDP dnsServer, upstreamCli;
WebServer web(80);
File blocklist;
uint32_t numHashes = 0, totalBlocked = 0, totalAllowed = 0;
uint8_t buf[1536];   // fits any non-fragmented UDP reply

// first-level flash index (sorted sample hashes) + small direct-mapped cache
static uint8_t blIndex[INDEX_ENTRIES][HASH_BYTES];
static uint8_t cacheKey[CACHE_SIZE][HASH_BYTES];
static uint8_t cacheRes[CACHE_SIZE];
static uint8_t cacheValid[CACHE_SIZE];
static uint8_t rangeBuf[MAX_RANGE * HASH_BYTES];

#ifndef MAX_CLIENTS
#define MAX_CLIENTS 96
#endif
#ifndef MAX_CUSTOM
#define MAX_CUSTOM 200
#endif
struct Dev { uint32_t ip; uint8_t mac[6]; uint32_t blocked, allowed, lastSeen; bool banned; String label; };
Dev clients[MAX_CLIENTS]; int numClients = 0;

String customDom[MAX_CUSTOM]; uint64_t customHash[MAX_CUSTOM]; int numCustom = 0;

static const int MAX_BAN = 32;
uint32_t bannedIP[MAX_BAN]; int numBanned = 0;

// remote blocklist auto-update
String updateUrl = "";              // URL of a prebuilt blocklist.bin
uint32_t updateIntervalH = 24;      // hours between auto-fetches
uint32_t lastCheckMs = 0;
String updateStatus = "never";

// remote firmware update (manual trigger only, no schedule)
String firmwareUpdateUrl = "";
String firmwareUpdateVer = "";
String firmwareUpdateStatus = "never";

// WiFi provisioning (captive portal)
Preferences prefs;
DNSServer   dnsPortal;
String      portalOpts;             // <option> list of scanned networks

// static IP configuration (persisted in NVS namespace "net")
static bool staticIpEnabled = false;
static IPAddress staticIp, staticMask, staticGw, staticDns;

// runtime admin passwords (NVS "auth" namespace overrides secrets.h)
static String webPass;
static String otaPass;

// blocking pause
bool     blockingOn = true;
uint32_t resumeAt   = 0;

// ---------- static IP helpers ----------
static bool loadStaticIpConfig() {
  prefs.begin("net", true);
  String ip   = prefs.getString("ip", "");
  String mask = prefs.getString("mask", "");
  String gw   = prefs.getString("gw", "");
  String dns  = prefs.getString("dns", "");
  prefs.end();
  if (ip.length() && mask.length() && gw.length()) {
    if (staticIp.fromString(ip) && staticMask.fromString(mask) && staticGw.fromString(gw)) {
      if (dns.length()) staticDns.fromString(dns);
      else              staticDns = staticGw;
      staticIpEnabled = true;
      return true;
    }
  }
  staticIpEnabled = false;
  return false;
}

static void saveStaticIpConfig(const IPAddress& ip, const IPAddress& mask,
                               const IPAddress& gw, const IPAddress& dns) {
  prefs.begin("net", false);
  prefs.putString("ip", ip.toString());
  prefs.putString("mask", mask.toString());
  prefs.putString("gw", gw.toString());
  prefs.putString("dns", dns.toString());
  prefs.end();
  staticIp = ip;
  staticMask = mask;
  staticGw = gw;
  staticDns = dns;
  staticIpEnabled = true;
}

static void clearStaticIpConfig() {
  prefs.begin("net", false);
  prefs.clear();
  prefs.end();
  staticIpEnabled = false;
}

static void applyStaticIpConfig() {
  if (!staticIpEnabled) return;
  IPAddress dns = staticDns;
  if ((uint32_t)dns == 0) dns = staticGw;
  if (WiFi.config(staticIp, staticGw, staticMask, dns)) {
    Serial.printf("WiFi: static IP %s/%s gw %s dns %s\n",
                  staticIp.toString().c_str(), staticMask.toString().c_str(),
                  staticGw.toString().c_str(), dns.toString().c_str());
  } else {
    Serial.println("WiFi: static IP config failed, continuing with DHCP");
  }
}

// ---------- runtime password helpers ----------
static void loadPasswords() {
  webPass = WEB_PASS;
  otaPass = OTA_PASS;
  prefs.begin("auth", true);
  String w = prefs.getString("web", "");
  String o = prefs.getString("ota", "");
  prefs.end();
  if (w.length()) webPass = w;
  if (o.length()) otaPass = o;
}

// ---------- hashing / matching ----------
static uint64_t fnv40(const char* s, size_t n) {
  uint64_t h = 0xcbf29ce484222325ULL;
  for (size_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= 0x100000001b3ULL; }
  return h & HASH_MASK;
}
static inline uint64_t unpackHash(const uint8_t* b) {
  uint64_t v = 0;
  for (int k = 0; k < HASH_BYTES; k++) v |= (uint64_t)b[k] << (8 * k);
  return v;
}
static inline void packHash(uint64_t h, uint8_t* b) {
  for (int k = 0; k < HASH_BYTES; k++) { b[k] = (uint8_t)h; h >>= 8; }
}

static void buildFlashIndex() {
  if (!blocklist || numHashes == 0) return;
  for (int i = 0; i < INDEX_ENTRIES; i++) {
    uint32_t pos = (uint32_t)((uint64_t)i * (numHashes - 1) / (INDEX_ENTRIES - 1));
    blocklist.seek((uint32_t)pos * HASH_BYTES);
    blocklist.read(blIndex[i], HASH_BYTES);
  }
  for (int i = 0; i < CACHE_SIZE; i++) cacheValid[i] = 0;
}

static bool inFlash(uint64_t h) {
  if (numHashes == 0) return false;
  uint64_t first = unpackHash(blIndex[0]);
  uint64_t last  = unpackHash(blIndex[INDEX_ENTRIES - 1]);
  if (h < first || h > last) return false;

  int lo = 0, hi = INDEX_ENTRIES - 2, seg = 0;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    uint64_t midv = unpackHash(blIndex[mid]);
    if (midv < h) {
      seg = mid;
      lo = mid + 1;
    } else if (midv > h) {
      hi = mid - 1;
    } else {
      return true;
    }
  }

  uint32_t startPos = (uint32_t)((uint64_t)seg * (numHashes - 1) / (INDEX_ENTRIES - 1));
  uint32_t endPos   = (uint32_t)((uint64_t)(seg + 1) * (numHashes - 1) / (INDEX_ENTRIES - 1));
  if (endPos >= numHashes) endPos = numHashes - 1;
  uint32_t rangeCount = endPos - startPos + 1;
  if (rangeCount > (uint32_t)MAX_RANGE) rangeCount = MAX_RANGE;

  blocklist.seek((uint32_t)startPos * HASH_BYTES);
  blocklist.read(rangeBuf, (uint32_t)rangeCount * HASH_BYTES);

  for (uint32_t i = 0; i < rangeCount; i++) {
    uint64_t v = unpackHash(rangeBuf + i * HASH_BYTES);
    if (v == h) return true;
    if (v > h) break;
  }
  return false;
}

static bool inCustom(uint64_t h) { for (int i = 0; i < numCustom; i++) if (customHash[i] == h) return true; return false; }

static bool isBlockedHash(uint64_t h) {
  if (inCustom(h)) return true;
  uint32_t slot = h & (CACHE_SIZE - 1);
  if (cacheValid[slot]) {
    uint8_t want[HASH_BYTES]; packHash(h, want);
    bool same = true;
    for (int k = 0; k < HASH_BYTES; k++) if (cacheKey[slot][k] != want[k]) { same = false; break; }
    if (same) return cacheRes[slot] != 0;
  }
  bool res = inFlash(h);
  cacheValid[slot] = 1;
  cacheRes[slot] = res ? 1 : 0;
  packHash(h, cacheKey[slot]);
  return res;
}

static bool isBlocked(const char* domain) {
  const char* p = domain;
  while (p && *p) {
    uint64_t h = fnv40(p, strlen(p));
    if (isBlockedHash(h)) return true;
    const char* dot = strchr(p, '.'); if (!dot) break;
    const char* next = dot + 1; if (!strchr(next, '.')) break; p = next;
  }
  return false;
}

// ---------- persistence ----------
static void loadCustom() {
  numCustom = 0; File f = LittleFS.open("/custom.txt", "r"); if (!f) return;
  while (f.available() && numCustom < MAX_CUSTOM) {
    String l = f.readStringUntil('\n'); l.trim(); l.toLowerCase();
    if (l.length() && l.indexOf('.') > 0) { customDom[numCustom] = l; customHash[numCustom] = fnv40(l.c_str(), l.length()); numCustom++; }
  }
  f.close();
}
static void saveCustom() { File f = LittleFS.open("/custom.txt", "w"); if (!f) return; for (int i = 0; i < numCustom; i++) f.println(customDom[i]); f.close(); }
static bool addCustom(String d) {
  d.trim(); d.toLowerCase(); if (d.startsWith("www.")) d = d.substring(4);
  if (!d.length() || d.indexOf('.') < 0 || numCustom >= MAX_CUSTOM) return false;
  for (int i = 0; i < numCustom; i++) if (customDom[i] == d) return false;
  customDom[numCustom] = d; customHash[numCustom] = fnv40(d.c_str(), d.length()); numCustom++; saveCustom(); return true;
}
static void removeCustom(String d) {
  d.toLowerCase();
  for (int i = 0; i < numCustom; i++) if (customDom[i] == d) {
    for (int j = i; j < numCustom - 1; j++) { customDom[j] = customDom[j+1]; customHash[j] = customHash[j+1]; }
    numCustom--; saveCustom(); return;
  }
}
static bool isBannedIP(uint32_t ip) { for (int i = 0; i < numBanned; i++) if (bannedIP[i] == ip) return true; return false; }
static void loadBanned() {
  numBanned = 0; File f = LittleFS.open("/banned.txt", "r"); if (!f) return;
  while (f.available() && numBanned < MAX_BAN) { String l = f.readStringUntil('\n'); l.trim(); IPAddress ip; if (l.length() && ip.fromString(l)) bannedIP[numBanned++] = (uint32_t)ip; }
  f.close();
}
static void saveBanned() {
  numBanned = 0;
  for (int i = 0; i < numClients && numBanned < MAX_BAN; i++) if (clients[i].banned) bannedIP[numBanned++] = clients[i].ip;
  File f = LittleFS.open("/banned.txt", "w"); if (!f) return;
  for (int i = 0; i < numBanned; i++) { IPAddress ip(bannedIP[i]); f.println(ip.toString()); }
  f.close();
}

// ---------- client table ----------
static void getMac(uint32_t ip, uint8_t* mac) {
  memset(mac, 0, 6);
  ip4_addr_t ipa; ipa.addr = ip;
  struct eth_addr* eth = nullptr; const ip4_addr_t* ipret = nullptr;
  for (struct netif* nif = netif_list; nif; nif = nif->next)
    if (etharp_find_addr(nif, &ipa, &eth, &ipret) >= 0 && eth) { memcpy(mac, eth->addr, 6); return; }
}
static Dev* getClient(uint32_t ip) {
  for (int i = 0; i < numClients; i++) if (clients[i].ip == ip) { clients[i].lastSeen = millis(); return &clients[i]; }
  if (numClients < MAX_CLIENTS) {
    Dev* c = &clients[numClients++];
    c->ip = ip; c->blocked = c->allowed = 0; c->lastSeen = millis(); c->banned = isBannedIP(ip); c->label = "";
    getMac(ip, c->mac); return c;
  }
  return nullptr;
}

// ---------- upstream resolver ----------
enum UpstreamMode { UP_BUILTIN, UP_ROUTER, UP_CUSTOM };
static const uint8_t MAX_UPSTREAMS = 4;
struct UpstreamEntry {
  IPAddress ip;
  uint32_t lastMs = 0, lastOk = 0;
  uint32_t requested = 0, answered = 0, used = 0;
  bool valid = false, lastSuccess = false;
};
static UpstreamMode upstreamMode = UP_BUILTIN;
static IPAddress upstreamSaved;
static IPAddress upstreamSavedList[MAX_UPSTREAMS];
static uint8_t upstreamCountSaved = 0;
static const char* upstreamSource = "built-in";
static UpstreamEntry upstreamList[MAX_UPSTREAMS];
static uint8_t upstreamCount = 0;
static uint32_t lastDnsProbe = 0;
static bool dnsProbeActive = false;
static uint32_t dnsProbeStart = 0;
static uint32_t dnsProbeSentAt[MAX_UPSTREAMS];
static bool dnsProbePending[MAX_UPSTREAMS];

static bool usableResolver(const IPAddress& ip) {
  return (uint32_t)ip != 0 && (uint32_t)ip != 0xFFFFFFFF;
}
static void clearUpstreamList() {
  upstreamCount = 0;
  for (uint8_t i = 0; i < MAX_UPSTREAMS; i++) {
    upstreamList[i].valid = false;
    upstreamList[i].lastSuccess = false;
    upstreamList[i].lastMs = 0;
    upstreamList[i].lastOk = 0;
    upstreamList[i].requested = 0;
    upstreamList[i].answered = 0;
    upstreamList[i].used = 0;
  }
}
static bool addUpstream(const IPAddress& ip) {
  if (!usableResolver(ip)) return false;
  for (uint8_t i = 0; i < upstreamCount; i++) {
    if (upstreamList[i].ip == ip) return false;
  }
  if (upstreamCount >= MAX_UPSTREAMS) return false;
  upstreamList[upstreamCount].ip = ip;
  upstreamList[upstreamCount].valid = true;
  upstreamList[upstreamCount].lastSuccess = false;
  upstreamList[upstreamCount].lastMs = 0;
  upstreamList[upstreamCount].lastOk = 0;
  upstreamList[upstreamCount].requested = 0;
  upstreamList[upstreamCount].answered = 0;
  upstreamList[upstreamCount].used = 0;
  upstreamCount++;
  return true;
}
static void upstreamApply() {
  const IPAddress self = WiFi.localIP();
  clearUpstreamList();
  if (upstreamMode == UP_CUSTOM) {
    upstreamDns = upstreamSaved;
    upstreamSource = "custom";
    if (upstreamCountSaved > 0) {
      for (uint8_t i = 0; i < upstreamCountSaved; i++) addUpstream(upstreamSavedList[i]);
    } else if ((uint32_t)upstreamSaved != 0) {
      addUpstream(upstreamSaved);
    }
    return;
  }
  if (upstreamMode == UP_ROUTER) {
    const IPAddress dhcp = WiFi.dnsIP(), gw = WiFi.gatewayIP();
    if ((uint32_t)dhcp != 0 && dhcp != self) {
      upstreamDns = dhcp;
      upstreamSource = "router (dhcp)";
      addUpstream(dhcp);
      return;
    }
    if ((uint32_t)gw != 0 && gw != self) {
      upstreamDns = gw;
      upstreamSource = "router (gateway)";
      addUpstream(gw);
      return;
    }
  }
  upstreamDns = UPSTREAM;
  upstreamSource = "built-in";
  addUpstream(UPSTREAM);
}
static void upstreamLoad() {
  upstreamMode = UP_BUILTIN;
  upstreamCountSaved = 0;
  File f = LittleFS.open("/upstream.cfg", "r");
  if (!f) { upstreamApply(); return; }
  bool hasIp = false;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (!line.length() || line.startsWith("#")) continue;
    if (line == "router") { upstreamMode = UP_ROUTER; continue; }
    IPAddress ip;
    if (ip.fromString(line) && usableResolver(ip)) {
      if (!hasIp) {
        upstreamSaved = ip;
        upstreamMode = UP_CUSTOM;
        hasIp = true;
      }
      if (upstreamCountSaved < MAX_UPSTREAMS) upstreamSavedList[upstreamCountSaved++] = ip;
      addUpstream(ip);
    }
  }
  f.close();
  if (upstreamCount == 0) upstreamApply();
  else {
    upstreamDns = upstreamList[0].ip;
    upstreamSource = upstreamMode == UP_ROUTER ? "router" : "custom";
  }
}
static void upstreamSave() {
  if (upstreamMode == UP_BUILTIN) {
    LittleFS.remove("/upstream.cfg");
    return;
  }
  File f = LittleFS.open("/upstream.cfg", "w");
  if (!f) return;
  if (upstreamMode == UP_ROUTER) f.println("router");
  else for (uint8_t i = 0; i < upstreamCountSaved; i++) f.println(upstreamSavedList[i].toString());
  f.close();
}
static String upstreamConfigText() {
  if (upstreamMode == UP_ROUTER) return "router";
  String out;
  for (uint8_t i = 0; i < upstreamCount; i++) {
    if (i) out += "\n";
    out += upstreamList[i].ip.toString();
  }
  return out;
}

// ---------- DNS ----------
static size_t parseQuery(const uint8_t* pkt, int len, char* out, uint16_t* qtype, int* qend) {
  if (len < 13) return 0;
  int i = 12; size_t o = 0;
  while (i < len) {
    uint8_t l = pkt[i++];
    if (l == 0) break;
    if (l & 0xC0) return 0;
    if (o + l + 1 >= 250 || i + l > len) return 0;
    if (o) out[o++] = '.';
    for (uint8_t k = 0; k < l; k++) out[o++] = tolower(pkt[i++]);
  }
  out[o] = 0;
  if (i + 4 > len) return 0;
  *qtype = (pkt[i] << 8) | pkt[i + 1];
  *qend = i + 4;
  if (o > 4 && strncmp(out, "www.", 4) == 0) { memmove(out, out + 4, o - 3); o -= 4; }
  return o;
}
static int buildBlocked(int qend, uint16_t qtype) {
  buf[2] = 0x81; buf[3] = 0x80; buf[6] = 0; buf[7] = (qtype == 1) ? 1 : 0; buf[8] = 0; buf[9] = 0; buf[10] = 0; buf[11] = 0;
  if (qtype != 1) return qend;
  const uint8_t ans[] = {0xC0,0x0C, 0,1, 0,1, 0,0,1,0x2C, 0,4, 0,0,0,0};
  memcpy(buf + qend, ans, sizeof(ans)); return qend + sizeof(ans);
}
static uint16_t dnsNextId = 1;

// One upstream UDP socket can have several outstanding queries.  Each slot
// remembers the original client so a fast answer can be forwarded.
static const uint8_t MAX_DNS_WAITERS = 8;
struct DnsSlot {
  bool active = false;
  uint16_t id = 0;
  uint32_t start = 0;
  uint32_t sentAt[MAX_UPSTREAMS] = {};
  bool pending[MAX_UPSTREAMS] = {};
  uint8_t qlen = 0;
  uint8_t q[260] = {};
  IPAddress clientIp;
  uint16_t clientPort = 0;
};
static DnsSlot dnsSlots[MAX_DNS_WAITERS];

static int forwardUpstream(int qlen, int qend, IPAddress cip, uint16_t cport) {
  if (upstreamCount == 0 || qlen < 13 || qlen > (int)sizeof(DnsSlot::q)) return 0;

  int slot = -1;
  for (uint8_t i = 0; i < MAX_DNS_WAITERS; i++) {
    if (!dnsSlots[i].active) { slot = i; break; }
  }
  if (slot < 0) return 0;

  const uint16_t wid = dnsNextId++;
  const int ql = qend - 12;
  DnsSlot& w = dnsSlots[slot];
  w = DnsSlot();
  w.active = true;
  w.id = wid;
  w.start = millis();
  w.qlen = (uint8_t)ql;
  w.clientIp = cip;
  w.clientPort = cport;
  if (ql > 0) memcpy(w.q, buf + 12, ql);

  uint8_t packet[260];
  memcpy(packet, buf, qlen);
  packet[0] = wid >> 8;
  packet[1] = wid & 0xFF;
  for (uint8_t i = 0; i < upstreamCount; i++) {
    w.pending[i] = true;
    w.sentAt[i] = millis();
    upstreamList[i].requested++;
    upstreamCli.beginPacket(upstreamList[i].ip, UPSTREAM_PORT);
    upstreamCli.write(packet, qlen);
    upstreamCli.endPacket();
  }
  return 0;
}

static void finishDnsSlot(uint8_t slot) {
  dnsSlots[slot].active = false;
}

static void dnsTimeoutPending() {
  uint32_t now = millis();
  for (uint8_t k = 0; k < MAX_DNS_WAITERS; k++) {
    DnsSlot& w = dnsSlots[k];
    if (!w.active) continue;
    if (now - w.start >= 1000) {
      for (uint8_t i = 0; i < upstreamCount; i++) {
        if (w.pending[i]) {
          w.pending[i] = false;
          upstreamList[i].lastSuccess = false;
        }
      }
      finishDnsSlot(k);
    }
  }
}

static void pollDnsResponses() {
  while (upstreamCli.parsePacket() > 0) {
    IPAddress remote = upstreamCli.remoteIP();
    uint16_t rp = upstreamCli.remotePort();
    int n = upstreamCli.read(buf, sizeof(buf));
    upstreamCli.flush();
    if (n < 12 || rp != UPSTREAM_PORT) continue;

    int slot = -1, idx = -1;
    for (uint8_t k = 0; k < MAX_DNS_WAITERS && slot < 0; k++) {
      DnsSlot& w = dnsSlots[k];
      if (!w.active || buf[0] != (w.id >> 8) || buf[1] != (w.id & 0xFF)) continue;
      if (w.qlen > 0 && (n < 12 + w.qlen || memcmp(buf + 12, w.q, w.qlen) != 0)) continue;
      for (uint8_t i = 0; i < upstreamCount; i++) {
        if (w.pending[i] && remote == upstreamList[i].ip) { slot = k; idx = i; break; }
      }
    }
    if (slot < 0 || idx < 0) continue;

    DnsSlot& w = dnsSlots[slot];
    uint32_t el = millis() - w.sentAt[idx];
    upstreamList[idx].lastMs = el;
    upstreamList[idx].lastSuccess = true;
    upstreamList[idx].lastOk = millis();
    upstreamList[idx].answered++;
    upstreamList[idx].used++;
    w.pending[idx] = false;

    dnsServer.beginPacket(w.clientIp, w.clientPort);
    dnsServer.write(buf, n);
    dnsServer.endPacket();
    finishDnsSlot(slot);
  }
}

static void dnsRetryPending() {
  uint32_t now = millis();
  for (uint8_t k = 0; k < MAX_DNS_WAITERS; k++) {
    DnsSlot& w = dnsSlots[k];
    if (!w.active) continue;
    for (uint8_t i = 0; i < upstreamCount; i++) {
      if (!w.pending[i] || now - w.sentAt[i] < 300) continue;
      uint8_t query[260];
      memcpy(query, w.q, w.qlen);
      query[0] = w.id >> 8;
      query[1] = w.id & 0xFF;
      w.sentAt[i] = now;
      upstreamList[i].requested++;
      upstreamCli.beginPacket(upstreamList[i].ip, UPSTREAM_PORT);
      upstreamCli.write(query, w.qlen);
      upstreamCli.endPacket();
    }
  }
}


static void startDnsProbe() {
  bool anyDnsWaiter = false;
  for (uint8_t i = 0; i < MAX_DNS_WAITERS; i++) if (dnsSlots[i].active) { anyDnsWaiter = true; break; }
  if (upstreamCount == 0 || dnsProbeActive || anyDnsWaiter || millis() - lastDnsProbe < 30000) return;
  lastDnsProbe = millis();
  dnsProbeActive = true;
  dnsProbeStart = millis();
  const uint16_t wid = (uint16_t)esp_random();
  uint8_t query[] = {0,0,1,0,0,1,0,0,0,0,0,0,7,'e','x','a','m','p','l','e',3,'c','o','m',0,0,1,0,1};
  query[0] = wid >> 8;
  query[1] = wid & 0xFF;
  for (uint8_t i = 0; i < upstreamCount; i++) {
    dnsProbePending[i] = true;
    dnsProbeSentAt[i] = millis();
    upstreamList[i].requested++;
    upstreamCli.beginPacket(upstreamList[i].ip, UPSTREAM_PORT);
    upstreamCli.write(query, sizeof(query));
    upstreamCli.endPacket();
  }
}

static void pollDnsProbe() {
  if (!dnsProbeActive) return;
  if (millis() - dnsProbeStart >= 300) {
    for (uint8_t i = 0; i < upstreamCount; i++) {
      if (dnsProbePending[i]) {
        dnsProbePending[i] = false;
        upstreamList[i].lastSuccess = false;
      }
    }
    dnsProbeActive = false;
    return;
  }
  while (upstreamCli.parsePacket() > 0) {
    IPAddress remote = upstreamCli.remoteIP();
    int n = upstreamCli.read(buf, sizeof(buf));
    upstreamCli.flush();
    if (n < 12 || upstreamCli.remotePort() != UPSTREAM_PORT) continue;
    for (uint8_t i = 0; i < upstreamCount; i++) {
      if (dnsProbePending[i] && remote == upstreamList[i].ip) {
        upstreamList[i].lastMs = millis() - dnsProbeSentAt[i];
        upstreamList[i].lastSuccess = true;
        upstreamList[i].lastOk = millis();
        upstreamList[i].answered++;
        dnsProbePending[i] = false;
        break;
      }
    }
  }
}

static bool handleDns() {
  bool did = false;
  for (int budget = 0; budget < 16; budget++) {
    int sz = dnsServer.parsePacket(); if (sz <= 0) break;
    did = true;
    IPAddress cip = dnsServer.remoteIP(); uint16_t cport = dnsServer.remotePort();
    int qlen = dnsServer.read(buf, sizeof(buf)); if (qlen < 13) continue;
    char domain[256]; uint16_t qtype = 0; int qend = qlen;
    size_t dl = parseQuery(buf, qlen, domain, &qtype, &qend);
    Dev* c = getClient((uint32_t)cip);
    bool ban = c && c->banned;
    bool blocked = ban || (blockingOn && dl && numHashes && isBlocked(domain));
    int rlen;
    if (blocked) { rlen = buildBlocked(qend, qtype); totalBlocked++; if (c) c->blocked++; }
    else {
      forwardUpstream(qlen, qend, cip, cport);
      totalAllowed++;
      if (c) c->allowed++;
    }
  }
  pollDnsResponses();
  dnsRetryPending();
  pollDnsProbe();
  return did;
}

// ---------- web ----------
static String macStr(const uint8_t* m) { char s[18]; snprintf(s, sizeof(s), "%02x:%02x:%02x:%02x:%02x:%02x", m[0],m[1],m[2],m[3],m[4],m[5]); return String(s); }
static String jesc(const String& s) { String o; for (char ch : s) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; } return o; }
static String htmlEscape(const String& s) {
  String o; o.reserve(s.length());
  for (char ch : s) {
    switch (ch) {
      case '&':  o += "&amp;";  break;
      case '<':  o += "&lt;";   break;
      case '>':  o += "&gt;";   break;
      case '"':  o += "&quot;"; break;
      case '\'': o += "&#39;";  break;
      default:   o += ch;
    }
  }
  return o;
}

#include "page.h"

static void handleStats() {
  uint32_t up = millis() / 1000;
  char ut[24]; snprintf(ut, sizeof(ut), "%ud %uh %um",
                        (unsigned)(up / 86400),
                        (unsigned)((up % 86400) / 3600),
                        (unsigned)((up % 3600) / 60));
  const esp_partition_t* runPart = esp_ota_get_running_partition();
  const char* slot = runPart ? runPart->label : "";
  const esp_partition_t* otaData = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, nullptr);
  String app0State = "missing";
  if (otaData) {
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    if (esp_ota_get_state_partition(otaData, &state) == ESP_OK) {
      switch (state) {
        case ESP_OTA_IMG_NEW: app0State = "new"; break;
        case ESP_OTA_IMG_PENDING_VERIFY: app0State = "pending-verify"; break;
        case ESP_OTA_IMG_VALID: app0State = "valid"; break;
        case ESP_OTA_IMG_INVALID: app0State = "invalid"; break;
        case ESP_OTA_IMG_ABORTED: app0State = "aborted"; break;
        default: app0State = "undefined"; break;
      }
    }
  }
  String dnsJson;
  for (uint8_t i = 0; i < upstreamCount; i++) {
    if (i) dnsJson += ",";
    uint32_t requested = upstreamList[i].requested;
    uint32_t answered = upstreamList[i].answered;
    uint8_t rate = requested ? (uint8_t)((answered * 100 + requested / 2) / requested) : 0;
    dnsJson += "{\"ip\":\"" + upstreamList[i].ip.toString() + "\",\"ms\":" +
               String(upstreamList[i].lastSuccess ? upstreamList[i].lastMs : 0) +
               ",\"ok\":" + String(upstreamList[i].lastSuccess ? "true" : "false") +
               ",\"req\":" + String(requested) +
               ",\"ans\":" + String(answered) +
               ",\"used\":" + String(upstreamList[i].used) +
               ",\"rate\":" + String(rate) + "}";
  }
  String j = "{\"ip\":\"" + WiFi.localIP().toString() + "\",\"blocked\":" + totalBlocked + ",\"allowed\":" + totalAllowed +
             ",\"domains\":" + numHashes + ",\"rssi\":" + WiFi.RSSI() + ",\"temp\":" + String(temperatureRead(), 1) +
             ",\"heap\":" + ESP.getFreeHeap() + ",\"uptime\":\"" + ut + "\"" +
             ",\"dns\":\"" + upstreamDns.toString() + "\",\"dnsSource\":\"" + upstreamSource + "\"" +
             ",\"dnsText\":\"" + jesc(upstreamConfigText()) + "\",\"dnsList\":[" + dnsJson + "]" +
             ",\"staticIp\":\"" + (staticIpEnabled ? staticIp.toString() : String("")) + "\"" +
             ",\"staticMask\":\"" + (staticIpEnabled ? staticMask.toString() : String("")) + "\"" +
             ",\"staticGw\":\"" + (staticIpEnabled ? staticGw.toString() : String("")) + "\"" +
             ",\"staticDns\":\"" + (staticIpEnabled ? staticDns.toString() : String("")) + "\"" +
             ",\"upurl\":\"" + jesc(updateUrl) + "\",\"upiv\":" + updateIntervalH + ",\"upstat\":\"" + jesc(updateStatus) + "\"" +
             ",\"fwurl\":\"" + jesc(firmwareUpdateUrl) + "\",\"fwver\":\"" + jesc(firmwareUpdateVer) +
             "\",\"fwstat\":\"" + jesc(firmwareUpdateStatus) + "\"" +
             ",\"blocking\":" + (blockingOn ? "true" : "false") +
             ",\"resumeIn\":" + (uint32_t)(!blockingOn && resumeAt ? (resumeAt - millis()) / 1000 : 0) +
             ",\"defcreds\":" + ((webPass == "CHANGE_ME_WEB_PASSWORD" || otaPass == "CHANGE_ME_OTA_PASSWORD") ? "true" : "false") +
             ",\"ver\":\"" + jesc(FW_VERSION) + "\",\"build\":\"" + jesc(FW_BUILD) +
             "\",\"chip\":\"" + jesc(ESP.getChipModel()) + "\",\"slot\":\"" + jesc(slot) +
             "\",\"app0\":\"" + jesc(app0State) + "\"" +
             ",\"clients\":[";
  for (int i = 0; i < numClients; i++) { Dev& c = clients[i]; IPAddress ip(c.ip);
    j += (i ? "," : ""); j += "{\"ip\":\"" + ip.toString() + "\",\"mac\":\"" + macStr(c.mac) + "\",\"blocked\":" + c.blocked + ",\"allowed\":" + c.allowed + ",\"banned\":" + (c.banned?"true":"false") + "}"; }
  j += "],\"custom\":[";
  for (int i = 0; i < numCustom; i++) { j += (i ? "," : ""); j += "\"" + jesc(customDom[i]) + "\""; }
  j += "]}";
  web.send(200, "application/json", j);
}

static const char* CSRF_HEADER = "X-Requested-With";
static const char* CSRF_VALUE  = "c3-adblock";
static bool requireAuth() {
  if (web.header(CSRF_HEADER) != CSRF_VALUE) { web.send(403, "text/plain", "missing CSRF header"); return false; }
  if (web.authenticate(WEB_USER, webPass.c_str())) return true;
  web.requestAuthentication();
  return false;
}
static void handleBan() {
  if (!requireAuth()) return;
  IPAddress ip; if (ip.fromString(web.arg("ip"))) { Dev* c = getClient((uint32_t)ip); if (c) { c->banned = !c->banned; saveBanned(); } }
  web.send(200, "text/plain", "ok");
}

// ---------- blocklist swap ----------
static void reopenBlocklist() {
  blocklist = LittleFS.open(BLOCKLIST_PATH, "r");
  numHashes = blocklist ? blocklist.size() / HASH_BYTES : 0;
  buildFlashIndex();
}
static size_t fsFree() {
  return LittleFS.totalBytes() - LittleFS.usedBytes();
}
static bool swapKeptLive = false;
static void beginBlocklistSwap(size_t expected) {
  LittleFS.remove("/blocklist.new");
  if (!expected && blocklist) expected = blocklist.size();
  swapKeptLive = expected && fsFree() > expected + 16384;
  if (!swapKeptLive) {
    if (blocklist) blocklist.close();
    numHashes = 0;
    LittleFS.remove(BLOCKLIST_PATH);
  }
  Serial.printf("[swap] incoming ~%u B, free %u B -> %s\n", (unsigned)expected, (unsigned)fsFree(),
                swapKeptLive ? "keeping live list during update" : "freed live list first");
}
static bool validBlocklistFile(const char* path, size_t expectSize, String& why) {
  File f = LittleFS.open(path, "r");
  if (!f) { why = "missing"; return false; }
  size_t sz = f.size();
  if (!sz || sz % HASH_BYTES) { f.close(); why = "size " + String((unsigned)sz) + " not a multiple of 5"; return false; }
  if (expectSize && sz != expectSize) { f.close(); why = "truncated (" + String((unsigned)sz) + "/" + String((unsigned)expectSize) + " B)"; return false; }
  uint8_t b[HASH_BYTES * 100]; uint64_t prev = 0; bool first = true; size_t idx = 0;
  while (f.available()) {
    int n = f.read(b, sizeof(b)); if (n <= 0) break;
    for (int k = 0; k + HASH_BYTES <= n; k += HASH_BYTES, idx++) {
      uint64_t v = unpackHash(b + k);
      if (!first && v <= prev) { f.close(); why = "not a sorted blocklist (entry " + String((unsigned)idx) + ")"; return false; }
      prev = v; first = false;
    }
  }
  f.close(); return true;
}
static bool commitNewBlocklist(size_t expectSize, String& why) {
  bool ok = validBlocklistFile("/blocklist.new", expectSize, why);
  if (ok) {
    if (blocklist) blocklist.close();
    LittleFS.remove(BLOCKLIST_PATH);
    LittleFS.rename("/blocklist.new", BLOCKLIST_PATH);
  } else {
    LittleFS.remove("/blocklist.new");
    Serial.printf("[swap] rejected: %s%s\n", why.c_str(), swapKeptLive ? " (kept current list)" : "");
    if (swapKeptLive) return false;
  }
  reopenBlocklist();
  return ok;
}

// ---------- OTA blocklist update ----------
static bool upOk = false;
static String upWhy;
static bool upAuthOk = false;
static File upFile;
static void handleUploadDone() {
  if (!upAuthOk) { web.requestAuthentication(); return; }
  web.send(upOk ? 200 : 500, "text/plain", upOk ? String("ok") : "rejected: " + upWhy);
}
static void handleUpload() {
  HTTPUpload& u = web.upload();
  switch (u.status) {
    case UPLOAD_FILE_START:
      upAuthOk = web.header(CSRF_HEADER) == CSRF_VALUE && web.authenticate(WEB_USER, webPass.c_str());
      if (!upAuthOk) { Serial.println("[ota] blocklist upload: auth/CSRF check failed"); break; }
      upOk = false;
      beginBlocklistSwap(web.clientContentLength());
      upFile = LittleFS.open("/blocklist.new", "w");
      Serial.printf("[ota] receiving %s\n", u.filename.c_str());
      break;
    case UPLOAD_FILE_WRITE:
      if (upAuthOk && upFile) upFile.write(u.buf, u.currentSize);
      break;
    case UPLOAD_FILE_END:
      if (!upAuthOk) break;
      if (upFile) upFile.close();
      upOk = commitNewBlocklist(0, upWhy);
      Serial.printf("[ota] %s -> %u domains\n", upOk ? "OK" : "REJECTED", numHashes);
      break;
    case UPLOAD_FILE_ABORTED:
      if (!upAuthOk) break;
      if (upFile) upFile.close();
      LittleFS.remove("/blocklist.new"); if (!swapKeptLive) reopenBlocklist();
      Serial.println("[ota] aborted");
      break;
  }
}

// ---------- remote blocklist auto-update ----------
static void loadUpdateCfg() {
  File f = LittleFS.open("/update.cfg", "r"); if (!f) return;
  updateUrl = f.readStringUntil('\n'); updateUrl.trim();
  String iv = f.readStringUntil('\n'); iv.trim(); if (iv.length()) updateIntervalH = iv.toInt();
  f.close(); if (updateIntervalH < 1) updateIntervalH = 1;
}
static void saveUpdateCfg() {
  File f = LittleFS.open("/update.cfg", "w"); if (!f) return;
  f.println(updateUrl); f.println(updateIntervalH); f.close();
}
static bool fetchBlocklist(String url) {
  url.trim(); if (!url.length()) { updateStatus = "no url set"; return false; }
  Serial.printf("[remote] GET %s\n", url.c_str());
  WiFiClientSecure cs;
  cs.setInsecure();                // blocklist isn't secret -> skip cert pinning
  WiFiClient cl;
  HTTPClient http; http.setTimeout(20000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  bool https = url.startsWith("https");
  if (!(https ? http.begin(cs, url) : http.begin(cl, url))) { updateStatus = "begin failed"; return false; }
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); updateStatus = "HTTP " + String(code); Serial.printf("[remote] %s\n", updateStatus.c_str()); return false; }
  int len = http.getSize();
  beginBlocklistSwap(len > 0 ? (size_t)len : 0);
  File f = LittleFS.open("/blocklist.new", "w");
  if (!f) { http.end(); updateStatus = "fs open failed"; if (!swapKeptLive) reopenBlocklist(); return false; }
  WiFiClient* stream = http.getStreamPtr(); uint8_t b[1024]; size_t total = 0; uint32_t idle = millis();
  while (http.connected() && (len < 0 || (int)total < len)) {
    size_t avail = stream->available();
    if (avail) { int n = stream->readBytes(b, avail > sizeof(b) ? sizeof(b) : avail); if (n > 0) { f.write(b, n); total += n; idle = millis(); } }
    else { if (millis() - idle > 15000) break; delay(2); }
  }
  f.close(); http.end();
  String why;
  bool ok = commitNewBlocklist(len > 0 ? (size_t)len : 0, why);
  updateStatus = ok ? ("ok: " + String(numHashes) + " domains")
                    : ("rejected: " + why + (swapKeptLive ? " (kept current list)" : ""));
  Serial.printf("[remote] %s\n", updateStatus.c_str());
  return ok;
}

// ---------- remote firmware update (manual only) ----------
static void loadFirmwareUpdateCfg() {
  File f = LittleFS.open("/fwupdate.cfg", "r");
  if (!f) return;
  firmwareUpdateUrl = f.readStringUntil('\n');
  firmwareUpdateUrl.trim();
  firmwareUpdateVer = f.readStringUntil('\n');
  firmwareUpdateVer.trim();
  // Backward compatibility: old fwupdate.cfg has only one line.
  if (!firmwareUpdateVer.length()) firmwareUpdateVer = "";
  f.close();
}
static void saveFirmwareUpdateCfg() {
  File f = LittleFS.open("/fwupdate.cfg", "w");
  if (!f) return;
  f.println(firmwareUpdateUrl);
  f.println(firmwareUpdateVer);
  f.close();
}
static void fetchFirmware(String url) {
  url.trim();
  if (!url.length()) { firmwareUpdateStatus = "no url set"; return; }
  Serial.printf("[fw-remote] GET %s\n", url.c_str());
  WiFiClientSecure cs;
  cs.setInsecure();  // 与 blocklist 远程更新一致；如需证书校验可替换为 setCACert
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(false);  // 我们手动控制重启时机
  t_httpUpdate_return ret = httpUpdate.update(cs, url);
  switch (ret) {
    case HTTP_UPDATE_FAILED:
      firmwareUpdateStatus = "failed: " + String(httpUpdate.getLastErrorString());
      Serial.printf("[fw-remote] %s\n", firmwareUpdateStatus.c_str());
      break;
    case HTTP_UPDATE_NO_UPDATES:
      firmwareUpdateStatus = "no updates";
      Serial.println("[fw-remote] no updates");
      break;
    case HTTP_UPDATE_OK:
      firmwareUpdateStatus = "ok, rebooting";
      Serial.println("[fw-remote] ok, rebooting");
      delay(500);
      ESP.restart();
      break;
  }
}

// ---------- firmware OTA (browser upload) ----------
static bool fwAuthOk = false;
static void handleFwUpdateDone() {
  if (!fwAuthOk) { web.requestAuthentication(); return; }
  bool ok = !Update.hasError();
  web.send(ok ? 200 : 500, "text/plain", ok ? "ok, rebooting" : "firmware update failed");
  if (ok) { delay(300); ESP.restart(); }
}
static void handleFwUpload() {
  HTTPUpload& u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    fwAuthOk = web.header(CSRF_HEADER) == CSRF_VALUE && web.authenticate(WEB_USER, webPass.c_str());
    if (!fwAuthOk) { Serial.println("[fw-ota] auth/CSRF check failed, rejecting flash"); return; }
    Serial.printf("[fw-ota] %s\n", u.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (!fwAuthOk) return;
    if (Update.write(u.buf, u.currentSize) != u.currentSize) Update.printError(Serial);
  } else if (u.status == UPLOAD_FILE_END) {
    if (!fwAuthOk) return;
    if (Update.end(true)) Serial.printf("[fw-ota] %u bytes OK\n", u.totalSize);
    else Update.printError(Serial);
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (!fwAuthOk) return;
    Update.abort();
    Serial.println("[fw-ota] aborted");
  }
}

// ---------- WiFi provisioning ----------
static bool hasCreds() {
  prefs.begin("wifi", true); bool nvs = prefs.getString("ssid", "").length() > 0; prefs.end();
  return nvs || (WIFI_SSID && *WIFI_SSID && strcmp(WIFI_SSID, "YOUR_WIFI_SSID") != 0);
}
static bool connectWiFi() {
  prefs.begin("wifi", true);
  String ss = prefs.getString("ssid", "");
  String pw = prefs.getString("pass", "");
  prefs.end();
  const char* ssid = ss.length() ? ss.c_str() : WIFI_SSID;
  const char* pass = ss.length() ? pw.c_str() : WIFI_PASS;
  if (!ssid || !*ssid || strcmp(ssid, "YOUR_WIFI_SSID") == 0) return false;
  Serial.printf("WiFi: connecting to \"%s\"%s\n", ssid, ss.length() ? " (provisioned)" : " (secrets.h)");
  WiFi.mode(WIFI_STA); WiFi.setSleep(false);
  applyStaticIpConfig();
  WiFi.begin(ssid, pass);
#if defined(WIFI_TX_POWER)
  WiFi.setTxPower((wifi_power_t)WIFI_TX_POWER);
#endif
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 30000) { delay(250); Serial.print("."); }
  Serial.println();
#if CONFIG_IDF_TARGET_ESP32C3 && !defined(WIFI_TX_POWER)
  // Some C3 SuperMini boards have a badly matched antenna and only work at reduced TX
  // power (#50). If full power didn't connect, retry once at 8.5 dBm before giving up.
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi: retrying at 8.5 dBm (C3 SuperMini antenna quirk)");
    WiFi.disconnect(); delay(200);
    applyStaticIpConfig();
    WiFi.begin(ssid, pass); WiFi.setTxPower(WIFI_POWER_8_5dBm);
    t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { delay(250); Serial.print("."); }
    Serial.println();
  }
#endif
  return WiFi.status() == WL_CONNECTED;
}

static void handlePortalRoot() {
  String html =
    "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>ESP32 AdBlock setup</title>"
    "<body style='font:16px system-ui,sans-serif;max-width:420px;margin:36px auto;padding:0 16px;background:#0d1117;color:#c9d1d9'>"
    "<h2>&#128737; ESP32 AdBlock &mdash; WiFi setup</h2>"
    "<p style='color:#8b949e'>Pick your network and enter its password. The device restarts and joins it.</p>"
    "<form method=POST action=/wifisave>"
    "<select name=s style='width:100%;box-sizing:border-box;padding:11px;margin:6px 0;border-radius:6px;border:1px solid #30363d;background:#161b22;color:#c9d1d9'>" + portalOpts + "</select>"
    "<input name=s2 placeholder='or type the WiFi name' style='width:100%;box-sizing:border-box;padding:11px;margin:6px 0;border-radius:6px;border:1px solid #30363d;background:#161b22;color:#c9d1d9'>"
    "<input name=p type=password placeholder='Password' style='width:100%;box-sizing:border-box;padding:11px;margin:6px 0;border-radius:6px;border:1px solid #30363d;background:#161b22;color:#c9d1d9'>"
    "<button style='width:100%;padding:12px;margin-top:8px;border-radius:6px;border:0;background:#3fb950;color:#000;font-weight:600;cursor:pointer'>Connect</button>"
    "</form></body>";
  web.send(200, "text/html", html);
}
static void handleWifiSave() {
  String ss = web.arg("s2"); ss.trim();
  if (!ss.length()) ss = web.arg("s");
  String pw = web.arg("p");
  if (!ss.length()) { web.send(400, "text/plain", "missing WiFi name"); return; }
  prefs.begin("wifi", false); prefs.putString("ssid", ss); prefs.putString("pass", pw); prefs.end();
  web.send(200, "text/html", "<!doctype html><meta charset=utf-8><body style='font:16px system-ui;text-align:center;margin-top:60px'>"
                             "&#9989; Saved. Restarting and joining <b>" + htmlEscape(ss) + "</b>&hellip;<br><br>"
                             "Reconnect your phone to your normal WiFi, then find the box at <b>c3adblock.local</b>.</body>");
  delay(900); ESP.restart();
}
static void startConfigPortal() {
  WiFi.mode(WIFI_STA);
  delay(200);
  int n = 0;
  for (int attempt = 1; attempt <= 3 && n <= 0; attempt++) {
    if (attempt > 1) delay(700);
    n = WiFi.scanNetworks();
    Serial.printf("[setup] scan %d/3: %d networks\n", attempt, n);
  }
  portalOpts = "<option value=''>-- pick your network --</option>";
  for (int i = 0; i < n && i < 15; i++) {
    const String s = WiFi.SSID(i);
    portalOpts += "<option value='" + htmlEscape(s) + "'>" + htmlEscape(s) + "</option>";
  }
  uint8_t mac[6]; WiFi.macAddress(mac);
  char ap[24]; snprintf(ap, sizeof(ap), "C3-AdBlock-%02X%02X", mac[4], mac[5]);
  WiFi.mode(WIFI_AP); WiFi.softAP(ap);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);  // the phone is right next to it; also avoids the
                                       // C3 SuperMini antenna quirk that hides the AP (#50)
  IPAddress apIP = WiFi.softAPIP();
  dnsPortal.start(53, "*", apIP);
  web.on("/", handlePortalRoot);
  web.on("/wifisave", HTTP_POST, handleWifiSave);
  web.onNotFound(handlePortalRoot);
  web.begin();
  Serial.printf("\n[setup] No WiFi. Join open network \"%s\" and a setup page pops up (or http://%s)\n",
                ap, apIP.toString().c_str());
  const bool configured = hasCreds();
  uint32_t t0 = millis();
  while (true) {
    dnsPortal.processNextRequest(); web.handleClient(); delay(2);
    if (WiFi.softAPgetStationNum() > 0) t0 = millis();
    if (configured && millis() - t0 > 180000UL) { Serial.println("[setup] retrying WiFi"); ESP.restart(); }
  }
}

void setup() {
  Serial.begin(115200); delay(300);
  Serial.println("\n[esp32-adblock] booting");
  if (!LittleFS.begin(true)) Serial.println("LittleFS FAILED");
  blocklist = LittleFS.open(BLOCKLIST_PATH, "r");
  if (blocklist) {
    numHashes = blocklist.size() / HASH_BYTES;
    Serial.printf("blocklist: %u domains\n", numHashes);
    buildFlashIndex();
  }
  loadCustom(); loadBanned(); loadUpdateCfg(); upstreamLoad();
  loadFirmwareUpdateCfg();
  loadStaticIpConfig();
  loadPasswords();
  Serial.printf("custom: %d, banned: %d\n", numCustom, numBanned);
  Serial.printf("[mem] free heap %u bytes\n", (unsigned)ESP.getFreeHeap());

#if CONFIG_IDF_TARGET_ESP32C3
  const int BOOT_PIN = 9;     // C3 BOOT button
#else
  const int BOOT_PIN = 0;     // classic ESP32 BOOT button (GPIO9 is a flash pin there)
#endif
  pinMode(BOOT_PIN, INPUT_PULLUP);
  if (digitalRead(BOOT_PIN) == LOW) { delay(60);
    if (digitalRead(BOOT_PIN) == LOW) {
      prefs.begin("wifi", false); prefs.clear(); prefs.end();
      prefs.begin("net", false);  prefs.clear(); prefs.end();
      Serial.println("[setup] BOOT held -> cleared saved WiFi and static IP");
    } }

  if (!connectWiFi()) startConfigPortal();
  Serial.printf("WiFi up: %s\n", WiFi.localIP().toString().c_str());
  upstreamApply();
  Serial.printf("upstream DNS: %s (%s)\n", upstreamDns.toString().c_str(), upstreamSource);
  if (MDNS.begin("c3adblock")) { MDNS.addService("http", "tcp", 80); Serial.println("dashboard: http://c3adblock.local"); }

  if (webPass == "CHANGE_ME_WEB_PASSWORD" || otaPass == "CHANGE_ME_OTA_PASSWORD")
    Serial.println("[WARN] secrets.h still has placeholder WEB_PASS/OTA_PASS — set real values via the dashboard.");

  dnsServer.begin(DNS_PORT); upstreamCli.begin(0);
  { const char* hdrs[] = { CSRF_HEADER }; web.collectHeaders(hdrs, 1); }
  web.on("/", []() { web.send_P(200, "text/html", PAGE); });
  web.on("/stats.json", handleStats);
  web.on("/ban", handleBan);
  web.on("/addblock", []() { if (!requireAuth()) return; addCustom(web.arg("d")); web.send(200, "text/plain", "ok"); });
  web.on("/unblock", []() { if (!requireAuth()) return; removeCustom(web.arg("d")); web.send(200, "text/plain", "ok"); });
  web.on("/pause", []() {
    if (!requireAuth()) return;
    long s = web.hasArg("s") ? web.arg("s").toInt() : 0;
    blockingOn = false; resumeAt = (s > 0) ? millis() + (uint32_t)s * 1000UL : 0;
    web.send(200, "text/plain", "paused");
  });
  web.on("/resume", []() { if (!requireAuth()) return; blockingOn = true; resumeAt = 0; web.send(200, "text/plain", "resumed"); });
  web.on("/forgetwifi", []() { if (!requireAuth()) return; web.send(200, "text/plain", "cleared — rebooting into setup portal");
    prefs.begin("wifi", false); prefs.clear(); prefs.end(); delay(500); ESP.restart(); });
  web.on("/upload", HTTP_POST, handleUploadDone, handleUpload);
  web.on("/update", HTTP_POST, handleFwUpdateDone, handleFwUpload);
  web.on("/fetchnow", []() { if (!requireAuth()) return; fetchBlocklist(updateUrl); web.send(200, "text/plain", updateStatus); });
  web.on("/setupdate", []() {
    if (!requireAuth()) return;
    if (web.hasArg("u")) updateUrl = web.arg("u");
    if (web.hasArg("h")) { updateIntervalH = web.arg("h").toInt(); if (updateIntervalH < 1) updateIntervalH = 1; }
    saveUpdateCfg(); web.send(200, "text/plain", "ok");
  });
  web.on("/setfwurl", []() {
    if (!requireAuth()) return;
    if (web.hasArg("u")) firmwareUpdateUrl = web.arg("u");
    if (web.hasArg("v")) firmwareUpdateVer = web.arg("v");
    saveFirmwareUpdateCfg();
    web.send(200, "text/plain", "ok");
  });
  web.on("/fetchfw", []() {
    if (!requireAuth()) return;
    if (web.hasArg("u") && web.arg("u").length()) firmwareUpdateUrl = web.arg("u");
    if (web.hasArg("v")) firmwareUpdateVer = web.arg("v");
    saveFirmwareUpdateCfg();

    // Resolve either {ver} templates or an existing /download/vX.Y.Z/ version path.
    String downloadUrl = firmwareUpdateUrl;
    if (downloadUrl.indexOf("{ver}") >= 0) {
      downloadUrl.replace("{ver}", firmwareUpdateVer);
    } else if (firmwareUpdateVer.length()) {
      int dl = downloadUrl.indexOf("/download/");
      if (dl >= 0) {
        int verStart = dl + 10;
        int verEnd = downloadUrl.indexOf('/', verStart);
        if (verEnd > verStart) {
          downloadUrl = downloadUrl.substring(0, verStart) + firmwareUpdateVer +
                        downloadUrl.substring(verEnd);
        }
      }
    }
    fetchFirmware(downloadUrl);
    web.send(200, "text/plain", firmwareUpdateStatus);
  });
  web.on("/setdns", []() {
    if (!requireAuth()) return;
    if (web.hasArg("reset")) {
      upstreamMode = UP_BUILTIN;
      upstreamCountSaved = 0;
      upstreamSaved = IPAddress();
    } else if (web.hasArg("router")) {
      upstreamMode = UP_ROUTER;
      upstreamCountSaved = 0;
      upstreamSaved = IPAddress();
    } else {
      String raw = web.hasArg("ips") ? web.arg("ips") : web.arg("ip");
      raw.replace(',', '\n');
      upstreamMode = UP_CUSTOM;
      upstreamCountSaved = 0;
      bool first = true;
      int pos = 0;
      while (pos < raw.length() && upstreamCountSaved < MAX_UPSTREAMS) {
        int nl = raw.indexOf('\n', pos);
        String token = nl < 0 ? raw.substring(pos) : raw.substring(pos, nl);
        token.trim();
        pos = nl < 0 ? raw.length() : nl + 1;
        if (!token.length()) continue;
        IPAddress v;
        if (!v.fromString(token) || !usableResolver(v)) {
          web.send(400, "text/plain", "invalid IPv4: " + token);
          return;
        }
        if (v == WiFi.localIP()) {
          web.send(400, "text/plain", "that is this device; pick another resolver");
          return;
        }
        bool dup = false;
        for (uint8_t i = 0; i < upstreamCountSaved; i++) {
          if (upstreamSavedList[i] == v) { dup = true; break; }
        }
        if (dup) continue;
        if (first) { upstreamSaved = v; first = false; }
        upstreamSavedList[upstreamCountSaved++] = v;
      }
      if (upstreamCountSaved == 0) {
        web.send(400, "text/plain", "no valid DNS server");
        return;
      }
    }
    upstreamSave();
    upstreamApply();
    Serial.printf("[dns] upstream -> %s (%s), %u server(s)\n",
                  upstreamDns.toString().c_str(), upstreamSource, upstreamCount);
    web.send(200, "text/plain", upstreamConfigText());
  });
  web.on("/setstaticip", []() {
    if (!requireAuth()) return;
    IPAddress ip, mask, gw, dns;
    if (!ip.fromString(web.arg("ip")) || !mask.fromString(web.arg("mask")) || !gw.fromString(web.arg("gw"))) {
      web.send(400, "text/plain", "invalid IP/mask/gw"); return;
    }
    if ((uint32_t)ip == 0 || (uint32_t)mask == 0 || (uint32_t)gw == 0) {
      web.send(400, "text/plain", "IP, mask and gateway must be non-zero"); return;
    }
    if (((uint32_t)ip & (uint32_t)mask) != ((uint32_t)gw & (uint32_t)mask)) {
      web.send(400, "text/plain", "IP and gateway are not in the same subnet"); return;
    }
    if (web.hasArg("dns") && web.arg("dns").length()) {
      if (!dns.fromString(web.arg("dns"))) { web.send(400, "text/plain", "invalid DNS"); return; }
    } else {
      dns = gw;
    }
    saveStaticIpConfig(ip, mask, gw, dns);
    web.send(200, "text/plain", "ok, rebooting");
    delay(300);
    ESP.restart();
  });
  web.on("/clearstaticip", []() {
    if (!requireAuth()) return;
    clearStaticIpConfig();
    web.send(200, "text/plain", "ok, rebooting");
    delay(300);
    ESP.restart();
  });
  web.on("/setpass", HTTP_POST, []() {
    if (!requireAuth()) return;
    String nw = web.arg("web");
    String no = web.arg("ota");
    if (!nw.length() && !no.length()) { web.send(400, "text/plain", "nothing to change"); return; }
    if (nw.length() && nw.length() < 8) { web.send(400, "text/plain", "WEB_PASS too short (min 8)"); return; }
    if (no.length() && no.length() < 8) { web.send(400, "text/plain", "OTA_PASS too short (min 8)"); return; }

    if (nw.length()) webPass = nw;
    if (no.length()) otaPass = no;

    prefs.begin("auth", false);
    prefs.putString("web", webPass);
    prefs.putString("ota", otaPass);
    prefs.end();

    Serial.println("[auth] passwords updated, rebooting");
    web.send(200, "text/plain", "ok, rebooting");
    delay(300);
    ESP.restart();
  });
  web.begin();
  ArduinoOTA.setHostname("c3adblock");
  ArduinoOTA.setPassword(otaPass.c_str());
  ArduinoOTA.begin();
  Serial.println("DNS :53 + dashboard :80 + OTA up");
}

void loop() {
  ArduinoOTA.handle();
  web.handleClient();
  bool busy = handleDns();
  startDnsProbe();
  if (!blockingOn && resumeAt && (int32_t)(millis() - resumeAt) >= 0) { blockingOn = true; resumeAt = 0; }
  if (updateUrl.length()) {               // periodic remote blocklist auto-update
    uint32_t now = millis();
    if (lastCheckMs == 0) lastCheckMs = now;   // skip an immediate fetch on boot
    else if (now - lastCheckMs >= updateIntervalH * 3600000UL) { lastCheckMs = now; fetchBlocklist(updateUrl); }
  }
  if (!busy) delay(1);   // sleep only when idle: full speed under load, cool when quiet
}
