pragma Singleton
import QtQuick

// A quote a day for Home: something to think about, not a slogan. Each is as its source has it
// (a translation named where the wording depends on one), and every one is checked against its
// author's work: no misattributed favourites.
//
// Which one: a shuffle of the list, fixed by the date, so every screen shows the same quote on a
// day and none comes back until all have been shown; then a new shuffle.
QtObject {
    readonly property var all: [
        { text: "Waste no more time arguing about what a good man should be. Be one.", by: "Marcus Aurelius", from: "Meditations" },
        { text: "The impediment to action advances action. What stands in the way becomes the way.", by: "Marcus Aurelius", from: "Meditations, tr. Gregory Hays" },
        { text: "Such as are your habitual thoughts, such also will be the character of your mind.", by: "Marcus Aurelius", from: "Meditations, tr. George Long" },
        { text: "If it is not right, do not do it; if it is not true, do not say it.", by: "Marcus Aurelius", from: "Meditations" },
        { text: "Dwell on the beauty of life. Watch the stars, and see yourself running with them.", by: "Marcus Aurelius", from: "Meditations, tr. Gregory Hays" },
        { text: "We are more often frightened than hurt; and we suffer more from imagination than from reality.", by: "Seneca", from: "Letters to Lucilius, tr. Richard Gummere" },
        { text: "While we are postponing, life speeds by.", by: "Seneca", from: "Letters to Lucilius, tr. Richard Gummere" },
        { text: "It is not that we have a short time to live, but that we waste a lot of it.", by: "Seneca", from: "On the Shortness of Life" },
        { text: "As is a tale, so is life: not how long it is, but how good it is, is what matters.", by: "Seneca", from: "Letters to Lucilius" },
        { text: "No man was ever wise by chance.", by: "Seneca", from: "Letters to Lucilius" },
        { text: "Men are disturbed not by the things which happen, but by the opinions about the things.", by: "Epictetus", from: "Enchiridion" },
        { text: "First say to yourself what you would be; and then do what you have to do.", by: "Epictetus", from: "Discourses" },
        { text: "No great thing is created suddenly.", by: "Epictetus", from: "Discourses" },
        { text: "A journey of a thousand miles begins with a single step.", by: "Lao Tzu", from: "Tao Te Ching" },
        { text: "Knowing others is intelligence; knowing yourself is true wisdom.", by: "Lao Tzu", from: "Tao Te Ching" },
        { text: "Better than a thousand hollow words is one word that brings peace.", by: "The Dhammapada", from: "" },
        { text: "The unexamined life is not worth living.", by: "Socrates", from: "Plato, Apology" },
        { text: "We are what we repeatedly do. Excellence, then, is not an act, but a habit.", by: "Will Durant", from: "The Story of Philosophy, on Aristotle" },
        { text: "Finish each day and be done with it. You have done what you could.", by: "Ralph Waldo Emerson", from: "a letter to his daughter" },
        { text: "The years teach much which the days never know.", by: "Ralph Waldo Emerson", from: "Experience" },
        { text: "Nothing great was ever achieved without enthusiasm.", by: "Ralph Waldo Emerson", from: "Circles" },
        { text: "It is not enough to be busy; so are the ants. The question is: What are we busy about?", by: "Henry David Thoreau", from: "a letter to H. G. O. Blake" },
        { text: "Our life is frittered away by detail. Simplify, simplify.", by: "Henry David Thoreau", from: "Walden" },
        { text: "The cost of a thing is the amount of what I will call life which is required to be exchanged for it.", by: "Henry David Thoreau", from: "Walden" },
        { text: "How we spend our days is, of course, how we spend our lives.", by: "Annie Dillard", from: "The Writing Life" },
        { text: "Tell me, what is it you plan to do with your one wild and precious life?", by: "Mary Oliver", from: "The Summer Day" },
        { text: "Attention is the beginning of devotion.", by: "Mary Oliver", from: "Upstream" },
        { text: "When we are no longer able to change a situation, we are challenged to change ourselves.", by: "Viktor Frankl", from: "Man's Search for Meaning" },
        { text: "Everything can be taken from a man but one thing: the last of the human freedoms, to choose one's attitude in any given set of circumstances.", by: "Viktor Frankl", from: "Man's Search for Meaning" },
        { text: "You may not control all the events that happen to you, but you can decide not to be reduced by them.", by: "Maya Angelou", from: "Letter to My Daughter" },
        { text: "The credit belongs to the man who is actually in the arena.", by: "Theodore Roosevelt", from: "Citizenship in a Republic" },
        { text: "Life is like riding a bicycle. To keep your balance you must keep moving.", by: "Albert Einstein", from: "a letter to his son Eduard" },
        { text: "How wonderful it is that nobody need wait a single moment before starting to improve the world.", by: "Anne Frank", from: "" },
        { text: "Optimism is the faith that leads to achievement.", by: "Helen Keller", from: "Optimism" },
        { text: "Be patient toward all that is unsolved in your heart and try to love the questions themselves.", by: "Rainer Maria Rilke", from: "Letters to a Young Poet" },
        { text: "Let everything happen to you: beauty and terror. Just keep going. No feeling is final.", by: "Rainer Maria Rilke", from: "Book of Hours, tr. Barrows and Macy" },
        { text: "Life can only be understood backwards; but it must be lived forwards.", by: "Søren Kierkegaard", from: "Journals" },
        { text: "In the depth of winter, I finally learned that within me there lay an invincible summer.", by: "Albert Camus", from: "Return to Tipasa" },
        { text: "The impeded stream is the one that sings.", by: "Wendell Berry", from: "The Real Work" },
        { text: "Those who contemplate the beauty of the earth find reserves of strength that will endure as long as life lasts.", by: "Rachel Carson", from: "The Sense of Wonder" },
        { text: "In every walk with nature one receives far more than he seeks.", by: "John Muir", from: "Steep Trails" },
        { text: "It is only with the heart that one can see rightly; what is essential is invisible to the eye.", by: "Antoine de Saint-Exupéry", from: "The Little Prince" },
        { text: "Perfection is achieved, not when there is nothing more to add, but when there is nothing left to take away.", by: "Antoine de Saint-Exupéry", from: "Wind, Sand and Stars" },
        { text: "Well done is better than well said.", by: "Benjamin Franklin", from: "Poor Richard's Almanack" },
        { text: "Success is to be measured not so much by the position that one has reached in life as by the obstacles which he has overcome.", by: "Booker T. Washington", from: "Up from Slavery" },
        { text: "If there is no struggle, there is no progress.", by: "Frederick Douglass", from: "" },
        { text: "Darkness cannot drive out darkness; only light can do that. Hate cannot drive out hate; only love can do that.", by: "Martin Luther King Jr.", from: "Strength to Love" },
        { text: "You must do the thing you think you cannot do.", by: "Eleanor Roosevelt", from: "You Learn by Living" },
        { text: "Don't let what you cannot do interfere with what you can do.", by: "John Wooden", from: "" },
        { text: "The first principle is that you must not fool yourself, and you are the easiest person to fool.", by: "Richard Feynman", from: "Cargo Cult Science" },
        { text: "If I have seen further it is by standing on the shoulders of Giants.", by: "Isaac Newton", from: "a letter to Robert Hooke" },
        { text: "It is good to have an end to journey toward; but it is the journey that matters, in the end.", by: "Ursula K. Le Guin", from: "The Left Hand of Darkness" },
        { text: "All we have to decide is what to do with the time that is given us.", by: "J. R. R. Tolkien", from: "The Fellowship of the Ring" },
        { text: "And now that you don't have to be perfect, you can be good.", by: "John Steinbeck", from: "East of Eden" },
        { text: "The world breaks every one and afterward many are strong at the broken places.", by: "Ernest Hemingway", from: "A Farewell to Arms" },
        { text: "I am large, I contain multitudes.", by: "Walt Whitman", from: "Song of Myself" },
        { text: "“Hope” is the thing with feathers that perches in the soul.", by: "Emily Dickinson", from: "" },
        { text: "In the beginner's mind there are many possibilities, but in the expert's there are few.", by: "Shunryu Suzuki", from: "Zen Mind, Beginner's Mind" },
        { text: "The only way to make sense out of change is to plunge into it, move with it, and join the dance.", by: "Alan Watts", from: "The Wisdom of Insecurity" },
        { text: "There is nothing so useless as doing efficiently that which should not be done at all.", by: "Peter Drucker", from: "" },
        { text: "Less, but better.", by: "Dieter Rams", from: "" },
        { text: "I arise in the morning torn between a desire to improve the world and a desire to enjoy the world. This makes it hard to plan the day.", by: "E. B. White", from: "" },
        { text: "All of humanity's problems stem from man's inability to sit quietly in a room alone.", by: "Blaise Pascal", from: "Pensées" },
        { text: "Loss is nothing else but change, and change is Nature's delight.", by: "Marcus Aurelius", from: "Meditations" },
    ]

    // Today's: `date` is any time on the day (local).
    function forDay(date) {
        const day = Math.floor((Date.UTC(date.getFullYear(), date.getMonth(), date.getDate())) / 86400000)
        const n = all.length
        const round = Math.floor(day / n)
        // The round's shuffle: Fisher–Yates with a small seeded generator (mulberry32).
        let seed = (round * 2654435761) >>> 0
        const next = () => {
            seed = (seed + 0x6D2B79F5) >>> 0
            let t = seed
            t = Math.imul(t ^ (t >>> 15), t | 1)
            t ^= t + Math.imul(t ^ (t >>> 7), t | 61)
            return ((t ^ (t >>> 14)) >>> 0) / 4294967296
        }
        const order = [...Array(n).keys()]
        for (let i = n - 1; i > 0; --i) {
            const j = Math.floor(next() * (i + 1))
            const swap = order[i]
            order[i] = order[j]
            order[j] = swap
        }
        return all[order[day % n]]
    }
}
