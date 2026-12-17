pragma Singleton
import QtQuick

// The time, for everything that shows it. Ticks as each minute turns, so a clock never runs up to a
// minute behind, and greetings follow the time of day.
QtObject {
    id: clock

    property date now: new Date()

    // 12- or 24-hour, as the system's locale writes times ("h:mm AP" or "HH:mm").
    readonly property bool twelveHour: /a/i.test(Qt.locale().timeFormat(Locale.ShortFormat))
    // The hour by hand when 12-hour: Qt only counts "h" in twelves when AP is in the same format.
    readonly property string time: twelveHour ? (now.getHours() % 12 || 12) + Qt.formatTime(now, ":mm")
                                              : Qt.formatTime(now, "HH:mm")
    readonly property string meridiem: twelveHour ? Qt.formatTime(now, "AP") : ""
    readonly property string date: Qt.formatDate(now, "dddd, MMMM d")

    // A countdown: "9:05", "1:02:03" (rounded up, so it shows 0:00 only at the end).
    function countdown(ms) {
        const s = Math.max(0, Math.ceil(ms / 1000))
        const h = Math.floor(s / 3600)
        const m = Math.floor((s % 3600) / 60)
        const two = n => (n < 10 ? "0" : "") + n
        return h > 0 ? h + ":" + two(m) + ":" + two(s % 60) : m + ":" + two(s % 60)
    }

    // A length in words: "10 min", "1 h 30 min", "45 s", "2 min 30 s".
    function length(ms) {
        const s = Math.round(ms / 1000)
        const h = Math.floor(s / 3600)
        const m = Math.floor((s % 3600) / 60)
        const parts = []
        if (h > 0) parts.push(h + " h")
        if (m > 0) parts.push(m + " min")
        if (s % 60 > 0 || parts.length === 0) parts.push((s % 60) + " s")
        return parts.join(" ")
    }

    // Fires just after the next minute begins; a new `now` sets the next interval, which restarts it.
    property Timer ticker: Timer {
        running: true
        repeat: true
        interval: 60000 - (clock.now.getSeconds() * 1000 + clock.now.getMilliseconds()) + 20
        onTriggered: clock.now = new Date()
    }
}
