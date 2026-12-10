#include <gtest/gtest.h>
#include "recorded_mdns_client.h"

TEST(MdnsClientRecordsTest, FlatEntriesOfOneRound)
{
    RecordedMdnsClient client;
    client.addRound();

    const std::multiset<EntryKey> expected = {
        {"acme_sn1._a._tcp.local.", {"10.0.0.10", "192.168.1.10"}, {"[fe80::10%3]"}, 7420, "acme_sn1.local."},
        {"acme_sn1._b._tcp.local.", {"10.0.0.10", "192.168.1.10"}, {"[fe80::10%3]"}, 7421, "acme_sn1.local."},
        {"printer._a._tcp.local.", {"192.168.1.20"}, {}, 631, "printer.local."},
        {"printer._a._tcp.local.", {"10.0.0.20"}, {}, 631, "printer.local."},
        {"lab-pc._b._tcp.local.", {"10.0.0.30", "192.168.1.30"}, {}, 7421, "lab-pc.local."},
        {"acme_sn9._b._tcp.local.", {"192.168.1.40"}, {}, 7421, "acme_sn9.local."},
    };

    ASSERT_EQ(entryKeys(client.getAvailableDevices()), expected);
}

TEST(MdnsClientRecordsTest, RecordsAreClearedAfterARound)
{
    RecordedMdnsClient client;
    client.addRound();
    client.getAvailableDevices();

    ASSERT_TRUE(client.getAvailableDevices().empty());
}
