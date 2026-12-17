pragma Singleton
import QtQuick

// The time, for everything that shows it. Ticks as each minute turns, so a clock never runs up to a
// minute behind, and greetings follow the time of day.
QtObject {
    id: clock

    property date now: new Date()

    // 12- or 24-hour, as the system's locale writes times ("h:mm AP" or "HH:mm").
    readonly property bool twelveHour: /a/i.test(Qt.locale().timeFormat(Locale.ShortFormat))
    readonly property string time: Qt.formatTime(now, twelveHour ? "h:mm" : "HH:mm")
    readonly property string meridiem: twelveHour ? Qt.formatTime(now, "AP") : ""
    readonly property string date: Qt.formatDate(now, "dddd, MMMM d")
    readonly property string shortDate: Qt.formatDate(now, "ddd d")

    // Fires just after the next minute begins; a new `now` sets the next interval, which restarts it.
    property Timer ticker: Timer {
        running: true
        repeat: true
        interval: 60000 - (clock.now.getSeconds() * 1000 + clock.now.getMilliseconds()) + 20
        onTriggered: clock.now = new Date()
    }
}
