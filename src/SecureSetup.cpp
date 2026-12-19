#include <Arduino.h>
#include <lwip/sockets.h>
#include <ArduinoJson.h>
#include <esp_https_server.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/sha256.h>
#include <esp_random.h>

// Der temporäre HTTPS-Dienst nimmt ausschließlich die Spulenwerk-Kopplung an.
extern String savePairing(const String &ip,const String &id,const String &psk);
static String pin;
static unsigned failures;
static uint8_t cert[1024], secret[256];

static int randomBytes(void*, unsigned char *p, size_t n) {
  esp_fill_random(p,n);
  return 0;
}

static bool credentials(httpd_ssl_config_t &cfg, String &fingerprint) {
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  mbedtls_x509write_cert crt;
  mbedtls_x509write_crt_init(&crt);
  const char *name="CN=Filamentwaage";
  unsigned char serial[12];
  randomBytes(nullptr,serial,sizeof(serial));
  serial[0]=1;
  bool ok=false;
  do {
    if(mbedtls_pk_setup(&pk,mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) ||
       mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1,mbedtls_pk_ec(pk),randomBytes,nullptr))break;
    mbedtls_x509write_crt_set_md_alg(&crt,MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&crt,&pk);
    mbedtls_x509write_crt_set_issuer_key(&crt,&pk);
    if(mbedtls_x509write_crt_set_serial_raw(&crt,serial,sizeof(serial)) ||
       mbedtls_x509write_crt_set_subject_name(&crt,name) ||
       mbedtls_x509write_crt_set_issuer_name(&crt,name) ||
       mbedtls_x509write_crt_set_validity(&crt,"20250101000000","20491231235959"))break;
    int a=mbedtls_x509write_crt_der(&crt,cert,sizeof(cert),randomBytes,nullptr);
    int b=mbedtls_pk_write_key_der(&pk,secret,sizeof(secret));
    if(a<=0 || b<=0)break;
    cfg.servercert=cert+sizeof(cert)-a;
    cfg.servercert_len=a;
    cfg.prvtkey_pem=secret+sizeof(secret)-b;
    cfg.prvtkey_len=b;
    unsigned char hash[32];
    if(mbedtls_sha256(cfg.servercert,a,hash,0))break;
    for(auto byte:hash) {
      char hex[3];
      snprintf(hex,sizeof(hex),"%02X",byte);
      fingerprint+=hex;
    }
    ok=fingerprint.length()==64;
  }while(false);
  mbedtls_x509write_crt_free(&crt);
  mbedtls_pk_free(&pk);
  return ok;
}

static esp_err_t handle(httpd_req_t *req) {
  httpd_resp_set_hdr(req,"Cache-Control","no-store");
  httpd_resp_set_type(req,"text/plain; charset=utf-8");
  char code[12]={};
  if(failures>=5)return httpd_resp_sendstr(req,"PIN gesperrt. Waage neu starten.");
  if(httpd_req_get_hdr_value_str(req,"X-Setup-Pin",code,sizeof(code))!=ESP_OK || pin!=code) {
    failures++;
    return httpd_resp_sendstr(req,"PIN falsch. Nach fünf Fehlern wird die Eingabe gesperrt.");
  }
  if(!req->content_len || req->content_len>512)return ESP_FAIL;
  char buf[513]={};
  for(size_t pos=0;pos<req->content_len;) {
    int n=httpd_req_recv(req,buf+pos,req->content_len-pos);
    if(n<=0)return ESP_FAIL;
    pos+=n;
  }

   sockaddr_storage peer{};
   socklen_t len=sizeof(peer);
   if(getpeername(httpd_req_to_sockfd(req),(sockaddr*)&peer,&len))return ESP_FAIL;
   char address[INET_ADDRSTRLEN];
   if(peer.ss_family==AF_INET)inet_ntop(AF_INET,&((sockaddr_in*)&peer)->sin_addr,address,sizeof(address));
   else {
     auto *a=&((sockaddr_in6*)&peer)->sin6_addr;
     if(!IN6_IS_ADDR_V4MAPPED(a))return ESP_FAIL;
     inet_ntop(AF_INET,a->s6_addr+12,address,sizeof(address));
   }
   JsonDocument d;
   if(deserializeJson(d,buf))return ESP_FAIL;
  return httpd_resp_sendstr(req,savePairing(address,d["device"]|"",d["psk"]|"").c_str());
}

bool startPortal(String &code,String &fingerprint) {
  httpd_ssl_config_t cfg=HTTPD_SSL_CONFIG_DEFAULT();
  cfg.httpd.stack_size=16384;
  cfg.httpd.max_open_sockets=2;
  cfg.httpd.lru_purge_enable=true;
  pin=code=String(10000000UL+esp_random()%90000000UL);
  httpd_handle_t h=nullptr;
  if(!credentials(cfg,fingerprint) || httpd_ssl_start(&h,&cfg)!=ESP_OK)return false;
  httpd_uri_t route={};
  route.uri="/pair";
  route.method=HTTP_POST;
  route.handler=handle;
  return httpd_register_uri_handler(h,&route)==ESP_OK;
}
