// Dayseemore OS – "storage" card: your Google account is running out of space. Add-on for cards.gs (separate project file).
// First, in the editor: Services + → Google Drive API → Add.

const STORAGE_FROM = 80;   // show the card when at least this many percent is used

const CARDS_DRIVE = {
  storage: {
    minutes: 60,
    make: () => {
      if (typeof Drive === 'undefined') throw new Error('add the Google Drive API service');
      const q = Drive.About.get({ fields: 'storageQuota' }).storageQuota, gb = x => x / 1073741824;
      const used = q.limit ? Math.floor(q.usage / q.limit * 100) : 0;     // no limit, nothing to show
      if (used < STORAGE_FROM) return null;
      return { title: 'Google storage', value: gb(q.usage).toFixed(1), unit: 'of ' + Math.round(gb(q.limit)) + ' GB', text: used + '% used: Drive, Gmail and Photos' };
    }
  }
};
