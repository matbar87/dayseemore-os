// Dayseemore OS – karta „dysk”: kończy się miejsce na koncie Google. Dodatek do karty.gs (osobny plik projektu).
// Najpierw w edytorze: Usługi + → Google Drive API → Dodaj.

const DYSK_OD = 80;      // pokaż, gdy zajęte jest co najmniej tyle procent

const KARTY_DYSK = {
  dysk: {
    minuty: 60,
    rob: () => {
      if (typeof Drive === 'undefined') throw new Error('dodaj usługę Google Drive API');
      const q = Drive.About.get({ fields: 'storageQuota' }).storageQuota, gb = x => x / 1073741824;
      const proc = q.limit ? Math.floor(q.usage / q.limit * 100) : 0;     // bez limitu nie ma czego pokazywać
      if (proc < DYSK_OD) return null;
      return { title: 'Miejsce na koncie', value: gb(q.usage).toFixed(1).replace('.', ','), unit: 'z ' + Math.round(gb(q.limit)) + ' GB', text: 'Zajęte ' + proc + '%: Dysk, Gmail i Zdjęcia' };
    }
  }
};
