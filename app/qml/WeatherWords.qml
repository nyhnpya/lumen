pragma Singleton
import QtQuick

// Weather in words and line icons: WMO weather codes, as Open-Meteo reports them. Shared by the
// weather card on Home and the screen saver.
QtObject {
    id: words

    function describe(code, isDay) {
        if (code === 0) return { text: isDay ? "Clear" : "Clear night", icon: isDay ? words.icons.sun : words.icons.moon }
        if (code === 1) return { text: "Mostly clear", icon: isDay ? words.icons.partly : words.icons.moon }
        if (code === 2) return { text: "Partly cloudy", icon: words.icons.partly }
        if (code === 3) return { text: "Cloudy", icon: words.icons.cloud }
        if (code === 45 || code === 48) return { text: "Fog", icon: words.icons.fog }
        if (code >= 51 && code <= 57) return { text: "Drizzle", icon: words.icons.rain }
        if (code >= 61 && code <= 67) return { text: code >= 65 ? "Heavy rain" : "Rain", icon: words.icons.rain }
        if (code >= 71 && code <= 77) return { text: "Snow", icon: words.icons.snow }
        if (code >= 80 && code <= 82) return { text: "Showers", icon: words.icons.rain }
        if (code === 85 || code === 86) return { text: "Snow showers", icon: words.icons.snow }
        if (code >= 95) return { text: "Thunderstorms", icon: words.icons.storm }
        return { text: "—", icon: words.icons.cloud }
    }
    readonly property var icons: ({
        sun: "M12 7a5 5 0 1 0 0 10a5 5 0 1 0 0-10M12 1.5v2M12 20.5v2M4.6 4.6l1.4 1.4M18 18l1.4 1.4M1.5 12h2M20.5 12h2M4.6 19.4L6 18M18 6l1.4-1.4",
        moon: "M20.5 13.5A8.5 8.5 0 1 1 10.5 3.5a6.5 6.5 0 0 0 10 10z",
        cloud: "M7 18.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 9.6A4.5 4.5 0 0 0 7 18.5z",
        partly: "M8 2.5v1.5M3.2 4.7l1 1M1.5 9.5H3M12.8 4.7l-1 1M4.8 12.6A3.6 3.6 0 1 1 11 7.8M9 20.5h8.5a3.5 3.5 0 0 0 .4-6.98A5 5 0 0 0 8.4 12.4A4 4 0 0 0 9 20.5z",
        rain: "M7 14.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 5.6A4.5 4.5 0 0 0 7 14.5zM8.5 17.5l-1 3M12.5 17.5l-1 3M16.5 17.5l-1 3",
        snow: "M7 14.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 5.6A4.5 4.5 0 0 0 7 14.5zM8 18h.01M12 18h.01M16 18h.01M10 21h.01M14 21h.01",
        storm: "M7 14.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 5.6A4.5 4.5 0 0 0 7 14.5zM13 15.5l-3 3.5h4l-3 3.5",
        fog: "M4 9h16M6 13h12M4 17h16M8 5h8",
        wind: "M3 9h11a3 3 0 1 0-3-3M3 15h15a3 3 0 1 1-3 3M3 12h8",
        drop: "M12 3.5s6 6.5 6 11a6 6 0 0 1-12 0c0-4.5 6-11 6-11z"
    })
}
