// Dayseemore OS – "youtube" card: subscribers and views of your channel. Add-on for cards.gs (separate project file).
// First, in the editor: Services + → YouTube Data API v3 → Add.

const CHANNEL = '';        // empty = the channel of the account running the script; or the ID of any channel (UC…)

const CARDS_YOUTUBE = {
  youtube: {
    minutes: 60,
    make: (_, t) => {
      if (typeof YouTube === 'undefined') throw new Error('add the YouTube Data API v3 service');
      const c = (YouTube.Channels.list('snippet,statistics', CHANNEL ? { id: CHANNEL } : { mine: true }).items || [])[0];
      if (!c) throw new Error('channel not found');
      const s = c.statistics, p = PropertiesService.getScriptProperties(), today = time(t, 'yyyy-MM-dd'), h = JSON.parse(p.getProperty('youtube') || '{}');
      h[today] = Number(s.viewCount);       // the last total of each day: the differences are daily views
      const dates = Object.keys(h).sort().slice(-15), kept = {};
      dates.forEach(d => kept[d] = h[d]);
      p.setProperty('youtube', JSON.stringify(kept));
      const daily = dates.slice(1).map((d, i) => Math.max(0, kept[d] - kept[dates[i]]));
      const short = n => n >= 1e6 ? (n / 1e6).toFixed(1) + 'M' : n >= 1e4 ? (n / 1e3).toFixed(1) + 'K' : String(n), hidden = s.hiddenSubscriberCount;
      return Object.assign({
        title: plain(c.snippet.title), value: short(Number(hidden ? s.viewCount : s.subscriberCount)), unit: hidden ? 'views' : 'subscribers',
        text: daily.length ? 'views today: ' + daily[daily.length - 1] : 'views: ' + short(Number(s.viewCount))
      }, daily.length >= 3 ? { chart: daily, mark: daily.length - 1 } : {});
    }
  }
};
