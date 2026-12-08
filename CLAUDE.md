# harbour-sailcamp

Klient Bandcamp dla Sailfish OS, skupiony na **Bandcamp Radio – The Metal Show**.

## Stan
Lista odcinków, szczegóły z tracklistą i odtwarzacz (wersja do testów na telefonie). API opisane w `docs/bandcamp-api.md` (przykłady w `docs/samples/`).

- C++ (`src/`): `BandcampApi` (singleton, UA przeglądarki, URL-e grafik),
  `EpisodeModel` (filtr po `showTitle`, domyślnie The Metal Show),
  `Episode` (szczegóły + `streamUrl`; `load()` przed każdym odtworzeniem),
  `TrackModel` (`indexAt(position)` = bieżący utwór),
  `Player` (globalny `player` w QML): QMediaPlayer, pozycja per odcinek w QSettings,
  seek ponawiany aż backend „trafi”, odzyskiwanie zerwanego strumienia (błąd,
  przedwczesny EOS, zawieszona pozycja) przez pobranie świeżego URL-a.
- MPRIS (`qml/components/Mpris.qml`): poprzedni/następny = utwory w audycji.
  Jednostki pozycji przyjęte jako ms – do potwierdzenia na ekranie blokady.
- Typy QML w module `harbour.sailcamp 1.0`.
- Build: `cd build-aarch64 && ~/SailfishOS/bin/sfdk -c target=SailfishOS-5.1.0.11-aarch64 build ../`

## Decyzje
- Stos: **C++/Qt + QML (Silica)**, Sailfish SDK (build engine jak w
  sąsiednich projektach w `/data/dev/code/sailfish/`). Rust rozważony, odrzucony
  na rzecz natywnego C++/Qt.
- Odtwarzanie: QtMultimedia, strumień `mp3-128` całej audycji, bieżący utwór
  z `tracks[].timecode`; MPRIS (Amber.Mpris) dla ekranu blokady/słuchawek;
  zapamiętywanie pozycji (audycje trwają ~2 h).
- Wishlista: odczyt z publicznego API, dodawanie przez `collect_item_cb`
  po zalogowaniu w WebView (ciasteczko `identity` + `crumb`).
- Zakup: tylko otwarcie `album_url` w przeglądarce.

## Pułapki
- Sailjail: zapis tylko w `~/.config/com.koszala/sailcamp/` (katalog!). Domyślny
  `QSettings()` pisze do `~/.config/com.koszala/sailcamp.conf` i cicho zawodzi →
  używać `settings()` z `Player.cpp` (AppConfigLocation). Objaw: brak wznawiania.
- Logi z telefonu: Sailjail kieruje stdout do journald →
  `QT_LOGGING_TO_CONSOLE=1 invoker --type=silica-qt5 /usr/bin/harbour-sailcamp 2>&1`
  albo `devel-su journalctl -f _COMM=harbour-sailcamp`.
- Strumień `mp3-128` działa z User-Agentem GStreamera (206 + Range) – sprawdzone curl-em.
- Sygnały stanu QMediaPlayer są podłączone jako Queued: handlery czytają bieżący
  stan z `m_player`, nie argument sygnału.
- Grafiki (sprawdzone curl-em 2026-12-08): `img/{id}_10.jpg` = 1200×675
  (nagłówek), `_9` = 210×210, `_2` = 350×350.
- Daty: `QLocale::c().toDateTime(…, "dd MMM yyyy HH:mm:ss 'GMT'")` zamiast
  `QDateTime::fromString`, bo w Qt 5 `MMM` może zależeć od lokalizacji systemu
  (środek ostrożności, nie sprawdzone na telefonie z polskim locale).

## Zakres MVP
1. Lista odcinków The Metal Show (filtr po znormalizowanym tytule).
2. Odtwarzacz z bieżącym utworem i tracklistą (skok do utworu).
3. Oznaczenie „na wishliście” + przycisk „kup” (przeglądarka).
4. Później: logowanie i dodawanie do wishlisty.

## Do zrobienia
- [x] Lista odcinków, tracklista, odtwarzacz, wznawianie (sprawdzone na Jolla Phone 2026).
- [ ] Wishlista: oznaczenie utworów z audycji + przycisk „kup” z ceną (MVP pkt 3).
- [ ] Feed fana `https://bandcamp.com/ammonium/feed` – nowe wydania od obserwowanych
      artystów/wytwórni. Nierozpoznane: endpoint (prawdopodobnie `/fan_dash_feed_updates`)
      i czy wymaga zalogowania (ciasteczko `identity`) – zbadać jak wishlistę.
- [ ] MPRIS: na ekranie blokady brak paska postępu/czasu. Sprawdzić, czy ekran blokady
      Sailfisha w ogóle go pokazuje (porównać z systemowym odtwarzaczem); jeśli tak –
      jednostki `position`/`duration` (ms vs µs) i sygnał `seeked`.
- [ ] Przetestować połączenie przychodzące (zewnętrzna pauza → przycisk „play”).
- [ ] Pauza po wyjęciu słuchawek.
- [ ] Dłuższe wznawianie strumienia przy braku sieci (teraz 6 prób, ~1 min).
- [ ] Logowanie (WebView) i dodawanie do wishlisty (MVP pkt 4).

## Odniesienia
- `../harbour-audioshelf` – istniejąca aplikacja audio autora (do podejrzenia:
  odtwarzacz, MPRIS, struktura projektu).
