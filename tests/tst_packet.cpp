#include "lifx/Messages.h"
#include "lifx/Packet.h"

#include <QtTest>

using namespace lumen::lifx;

class TestPacket : public QObject
{
    Q_OBJECT

private slots:
    // The worked SetColor example from the LIFX LAN protocol documentation.
    void setColorMatchesDocumentedBytes()
    {
        Header h;
        h.type = +MessageType::LightSetColor;
        const QByteArray bytes = encode(h, encodeSetColor({ 0x5555, 0xFFFF, 0xFFFF, 3500 }, 1024));

        const QByteArray expected = QByteArray::fromHex(
            "31000034" "00000000" "0000000000000000" "000000000000" "00" "00"
            "0000000000000000" "6600" "0000"
            "00" "5555" "FFFF" "FFFF" "AC0D" "00040000");
        QCOMPARE(bytes.toHex(), expected.toHex());
    }

    void waveformAndInfoPayloads()
    {
        WaveformRequest w;
        w.color = { 100, 200, 300, 4000 };
        w.periodMs = 600;
        w.cycles = 3;
        const QByteArray bytes = encodeSetWaveform(w);
        QCOMPARE(bytes.size(), 21);   // reserved, transient, HSBK, period, cycles (f32), skew, waveform
        QCOMPARE(bytes.toHex(), QByteArray("0001" "6400" "c800" "2c01" "a00f" "58020000" "00004040" "0000" "04"));
        const auto back = decodeSetWaveform(bytes);
        QVERIFY(back);
        QCOMPARE(back->color, w.color);
        QCOMPARE(back->cycles, 3.0f);

        const auto info = decodeInfo(encodeInfo({ 1, 2'000'000'000, 3 }));
        QVERIFY(info);
        QCOMPARE(info->uptime, quint64(2'000'000'000));
        QVERIFY(!decodeInfo(QByteArray(23, '\0')));
    }

    void setAccessPointPayload()
    {
        const QByteArray bytes = encodeSetAccessPoint({ QStringLiteral("LivingRoom"), QStringLiteral("hunter22"), WifiSecurity::Wpa2AesPsk });
        QCOMPARE(bytes.size(), 98);   // interface, SSID[32], password[64], security
        QCOMPARE(int(uchar(bytes[0])), 2);
        QCOMPARE(bytes.mid(1, 10), QByteArray("LivingRoom"));
        QCOMPARE(int(bytes[11]), 0);
        QCOMPARE(bytes.mid(33, 8), QByteArray("hunter22"));
        QCOMPARE(int(uchar(bytes[97])), 5);
        const auto back = decodeSetAccessPoint(bytes);
        QVERIFY(back);
        QCOMPARE(back->ssid, QStringLiteral("LivingRoom"));
        QCOMPARE(back->password, QStringLiteral("hunter22"));

        QVERIFY(encodeSetAccessPoint({ QString(33, QLatin1Char('x')), {}, WifiSecurity::Open }).isEmpty());
        QVERIFY(encodeSetAccessPoint({ {}, {}, WifiSecurity::Open }).isEmpty());
        QCOMPARE(messageName(305), QStringLiteral("SetAccessPoint (305)"));
    }

    void roundTripAddressedRequest()
    {
        Header h;
        h.source = 0xCAFEBABE;
        h.target = *serialFromString(QStringLiteral("d0:73:d5:12:4a:1f"));
        h.resRequired = true;
        h.sequence = 42;
        h.type = +MessageType::GetLabel;

        const auto packet = decode(encode(h));
        QVERIFY(packet);
        QCOMPARE(packet->header.size, quint16(kHeaderSize));
        QVERIFY(!packet->header.tagged);
        QCOMPARE(packet->header.source, 0xCAFEBABE);
        QCOMPARE(serialToString(packet->header.target), QStringLiteral("d0:73:d5:12:4a:1f"));
        QVERIFY(packet->header.resRequired);
        QVERIFY(!packet->header.ackRequired);
        QCOMPARE(packet->header.sequence, quint8(42));
        QCOMPARE(packet->header.type, +MessageType::GetLabel);
    }

    void rejectsMalformed()
    {
        QVERIFY(!decode(QByteArray(10, '\0')));

        QByteArray wrongSize = encode(Header{});
        wrongSize.append('\0');
        QVERIFY(!decode(wrongSize));
    }

    void decodesLightState()
    {
        QByteArray payload(52, '\0');
        auto *p = reinterpret_cast<uchar *>(payload.data());
        qToLittleEndian<quint16>(21845, p);
        qToLittleEndian<quint16>(65535, p + 2);
        qToLittleEndian<quint16>(32768, p + 4);
        qToLittleEndian<quint16>(2700, p + 6);
        qToLittleEndian<quint16>(65535, p + 10);
        memcpy(payload.data() + 12, "Floor Lamp", 10);

        const auto s = decodeLightState(payload);
        QVERIFY(s);
        QCOMPARE(s->color, (Hsbk{ 21845, 65535, 32768, 2700 }));
        QVERIFY(s->powered);
        QCOMPARE(s->label, QStringLiteral("Floor Lamp"));
    }

    void labelIsPaddedAndTruncated()
    {
        QCOMPARE(encodeLabel(QStringLiteral("Desk")).size(), 32);
        QCOMPARE(*decodeLabel(encodeLabel(QStringLiteral("Desk"))), QStringLiteral("Desk"));
        QCOMPARE(decodeLabel(encodeLabel(QString(40, QLatin1Char('x'))))->size(), 32);
    }
};

QTEST_GUILESS_MAIN(TestPacket)
#include "tst_packet.moc"
