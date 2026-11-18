#include "nb_net_diag.h"
#include "nb_test.h"

static void test_reasons_become_causes(void) {
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_NONE, nb_wifi_cause_from_reason(0));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_NOT_FOUND, nb_wifi_cause_from_reason(201));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_PASSWORD, nb_wifi_cause_from_reason(202));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_PASSWORD, nb_wifi_cause_from_reason(15));   // 4-way timeout
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_PASSWORD, nb_wifi_cause_from_reason(204));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_SECURITY, nb_wifi_cause_from_reason(210));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_SECURITY, nb_wifi_cause_from_reason(20));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_WEAK_SIGNAL, nb_wifi_cause_from_reason(200));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_WEAK_SIGNAL, nb_wifi_cause_from_reason(212));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_ROUTER_FULL, nb_wifi_cause_from_reason(5));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_REJECTED, nb_wifi_cause_from_reason(203));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_TIMEOUT, nb_wifi_cause_from_reason(205));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_LEFT, nb_wifi_cause_from_reason(8));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_LEFT, nb_wifi_cause_from_reason(207));      // roaming
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_OTHER, nb_wifi_cause_from_reason(1));
    NB_CHECK_EQ_INT(NB_WIFI_CAUSE_OTHER, nb_wifi_cause_from_reason(999));
}

static void test_cause_texts(void) {
    NB_CHECK_EQ_STR("password_refused", nb_wifi_cause_name(NB_WIFI_CAUSE_PASSWORD));
    NB_CHECK_EQ_STR("o roteador recusou a senha", nb_wifi_cause_text(NB_WIFI_CAUSE_PASSWORD));
    // Causes that explain nothing say nothing.
    NB_CHECK_EQ_STR("", nb_wifi_cause_text(NB_WIFI_CAUSE_NONE));
    NB_CHECK_EQ_STR("", nb_wifi_cause_text(NB_WIFI_CAUSE_LEFT));
    for (int c = NB_WIFI_CAUSE_NOT_FOUND; c <= NB_WIFI_CAUSE_OTHER; c++) {
        if (c == NB_WIFI_CAUSE_LEFT) continue;
        NB_CHECK(nb_wifi_cause_text((nb_wifi_cause_t)c)[0] != '\0');
    }
}

static void test_signal_buckets(void) {
    NB_CHECK_EQ_INT(NB_SIGNAL_STRONG, nb_signal_from_rssi(-40));
    NB_CHECK_EQ_INT(NB_SIGNAL_STRONG, nb_signal_from_rssi(-60));
    NB_CHECK_EQ_INT(NB_SIGNAL_GOOD, nb_signal_from_rssi(-61));
    NB_CHECK_EQ_INT(NB_SIGNAL_GOOD, nb_signal_from_rssi(-70));
    NB_CHECK_EQ_INT(NB_SIGNAL_WEAK, nb_signal_from_rssi(-80));
    NB_CHECK_EQ_INT(NB_SIGNAL_VERY_WEAK, nb_signal_from_rssi(-81));
    NB_CHECK_EQ_STR("very_weak", nb_signal_name(NB_SIGNAL_VERY_WEAK));
}

static void test_verdicts(void) {
    const nb_reach_t ok = {true, true, true};
    const nb_reach_t no_dns = {true, false, false};
    const nb_reach_t no_tcp = {true, true, false};
    const nb_reach_t skipped = {false, false, false};

    NB_CHECK_EQ_INT(NB_NET_VERDICT_NO_WIFI, nb_net_verdict(false, &ok, 1));
    NB_CHECK_EQ_INT(NB_NET_VERDICT_UNKNOWN, nb_net_verdict(true, NULL, 0));
    NB_CHECK_EQ_INT(NB_NET_VERDICT_UNKNOWN, nb_net_verdict(true, &skipped, 1));

    nb_reach_t two[2] = {ok, ok};
    NB_CHECK_EQ_INT(NB_NET_VERDICT_REACHABLE, nb_net_verdict(true, two, 2));
    two[1] = skipped;  // an unconfigured server does not count
    NB_CHECK_EQ_INT(NB_NET_VERDICT_REACHABLE, nb_net_verdict(true, two, 2));
    two[1] = no_tcp;
    NB_CHECK_EQ_INT(NB_NET_VERDICT_PARTIAL, nb_net_verdict(true, two, 2));
    two[0] = no_dns;
    two[1] = no_dns;
    NB_CHECK_EQ_INT(NB_NET_VERDICT_NO_DNS, nb_net_verdict(true, two, 2));
    two[1] = no_tcp;  // one name resolves: DNS works, the servers do not
    NB_CHECK_EQ_INT(NB_NET_VERDICT_NO_ROUTE, nb_net_verdict(true, two, 2));
    // tcp_ok without dns_ok cannot be a reach.
    const nb_reach_t odd = {true, false, true};
    NB_CHECK_EQ_INT(NB_NET_VERDICT_NO_DNS, nb_net_verdict(true, &odd, 1));

    NB_CHECK_EQ_STR("dns_failing", nb_net_verdict_name(NB_NET_VERDICT_NO_DNS));
    NB_CHECK_EQ_STR("", nb_net_verdict_text(NB_NET_VERDICT_REACHABLE));
    NB_CHECK(nb_net_verdict_text(NB_NET_VERDICT_NO_ROUTE)[0] != '\0');
}

static void test_url_host_port(void) {
    char host[32];
    uint16_t port = 0;
    NB_CHECK(nb_url_host_port("https://api.tenclass.net/xiaozhi/ota/", host, sizeof host, &port));
    NB_CHECK_EQ_STR("api.tenclass.net", host);
    NB_CHECK_EQ_INT(443, port);
    NB_CHECK(nb_url_host_port("wss://api.tenclass.net/xiaozhi/v1/", host, sizeof host, &port));
    NB_CHECK_EQ_INT(443, port);
    NB_CHECK(nb_url_host_port("ws://192.168.1.10:8000", host, sizeof host, &port));
    NB_CHECK_EQ_STR("192.168.1.10", host);
    NB_CHECK_EQ_INT(8000, port);
    NB_CHECK(nb_url_host_port("http://h?x=1", host, sizeof host, &port));
    NB_CHECK_EQ_STR("h", host);
    NB_CHECK_EQ_INT(80, port);
    NB_CHECK(nb_url_host_port("https://user:pw@h.io:8443/p", host, sizeof host, &port));
    NB_CHECK_EQ_STR("h.io", host);
    NB_CHECK_EQ_INT(8443, port);

    NB_CHECK(!nb_url_host_port("mqtt://h", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://:443/", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://h:/", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://h:0", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://h:65536", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://h:12a", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://[::1]:443/", host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port("https://a-very-long-host-name-that-does-not-fit.example",
                               host, sizeof host, &port));
    NB_CHECK(!nb_url_host_port(NULL, host, sizeof host, &port));
}

static void test_endpoint_host_port(void) {
    char host[32];
    uint16_t port = 0;
    NB_CHECK(nb_endpoint_host_port("mqtt.xiaozhi.me", 8883, host, sizeof host, &port));
    NB_CHECK_EQ_STR("mqtt.xiaozhi.me", host);
    NB_CHECK_EQ_INT(8883, port);
    NB_CHECK(nb_endpoint_host_port("mqtt.xiaozhi.me:1883", 8883, host, sizeof host, &port));
    NB_CHECK_EQ_INT(1883, port);
    NB_CHECK(!nb_endpoint_host_port("", 8883, host, sizeof host, &port));
    NB_CHECK(!nb_endpoint_host_port("mqtts://h:8883", 8883, host, sizeof host, &port));
    NB_CHECK(!nb_endpoint_host_port("h:x", 8883, host, sizeof host, &port));
}

int main(void) {
    test_reasons_become_causes();
    test_cause_texts();
    test_signal_buckets();
    test_verdicts();
    test_url_host_port();
    test_endpoint_host_port();
    NB_TEST_MAIN_END();
}
