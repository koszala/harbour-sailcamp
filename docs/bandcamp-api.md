# Bandcamp – nieoficjalne API (zweryfikowane 2026-12-08)

Bandcamp nie ma publicznego API dla słuchaczy (zamknięte ~2013; istniejące
OAuth „Account API” jest tylko dla sprzedawców: sprzedaż/merch). Wszystko
poniżej to endpointy używane przez stronę i oficjalną aplikację –
nieudokumentowane, mogą się zmienić bez ostrzeżenia. Wszystkie przetestowane
`curl`-em (zwykły User-Agent przeglądarki) 2026-12-08, zwracały HTTP 200.

Przykładowe odpowiedzi: `docs/samples/`.

## Bandcamp Radio (cel aplikacji: The Metal Show)

### Lista odcinków
`GET https://bandcamp.com/api/bcweekly/3/list`

- `results[]`: `id`, `title`, `subtitle`, `date`, `published_date`, `desc`,
  `image_id`, `screen_image_id`, `v2_image_id`, `image_caption` (HTML), `button_color`.
- Zwraca całe archiwum (997 odcinków), bez stronicowania.
- Filtrowanie po `title` – **trzeba normalizować** (`trim()`): istnieje
  „The Metal Show” i „The Metal Show ” (spacja). Metal Show: 152 odcinki.
  Inne niespójności: „The Hip Hop Show” vs „The Hip-Hop Show”.

### Szczegóły odcinka
`GET https://bandcamp.com/api/bcweekly/3/get?id=<show_id>`

- `audio_stream["mp3-128"]` – cała audycja jako jeden MP3 (ok. 2 h dla Metal Show).
  - To `https://bandcamp.com/stream_redirect?enc=mp3-128&track_id=…&ts=…&t=…`,
    przekierowuje na `t4.bcbits.com/stream/…` z ważnością ~24 h; obsługuje
    Range (HTTP 206) → seek działa.
  - **Nie cache'ować URL-a** – pobierać `get` przed każdym odtworzeniem.
- `audio_duration` (sekundy, float).
- `tracks[]` – tracklista:
  - `timecode` – sekunda w audycji, od której gra utwór.
    Bieżący utwór = ostatni z `timecode <= position`.
  - `track_id`, `album_id`, `band_id`, `title`, `artist`, `album_title`,
    `location_text`, `label`
  - `track_url`, `album_url`, `url`, `url_hints{subdomain, slug, item_type}`
  - `track_art_id`, `bio_image_id`, `package_image_ids[]`, `merch_ids[]`
  - `price`, `currency`, `is_set_price` (false ≈ „name your price” od minimum),
    `is_purchasable`, `is_preorder`, `require_email`

### Grafiki (z pamięci, nie testowane)
- `https://f4.bcbits.com/img/{image_id}_0.jpg` – grafiki audycji
- `https://f4.bcbits.com/img/a{art_id}_10.jpg` – okładki albumów

## Pozostałe przydatne endpointy

| Endpoint | Metoda | Opis |
|---|---|---|
| `/api/mobile/24/tralbum_details?band_id=&tralbum_id=&tralbum_type=a` | GET | album ze strumieniami utworów |
| `/api/mobile/24/band_details?band_id=` | GET | artysta + dyskografia |
| `/api/bcsearch_public_api/1/autocomplete_elastic` | POST JSON `{"search_text":"…","search_filter":"","full_page":false,"fan_id":null}` | wyszukiwarka |
| `/api/discover/1/discover_web` | POST JSON `{"category_id":0,"tag_norm_names":["metal"],"geoname_id":0,"slice":"top","size":20,"cursor":"*","include_result_types":["a","s"]}` | Discover |

## Wishlista

### Odczyt (bez logowania, gdy wishlista publiczna)
1. `fan_id`: z `data-blob` na `https://bandcamp.com/<username>/wishlist`
   → `fan_data.fan_id`. Konto autora: `ammonium`, `fan_id` = **3179257**.
2. `POST https://bandcamp.com/api/fancollection/1/wishlist_items`
   `{"fan_id":3179257,"older_than_token":"9999999999::a::","count":20}`
   - stronicowanie: `last_token` → `older_than_token`, dopóki `more_available`.
   - `count: 1000` zwróciło całość (974) jednym żądaniem.
   - pola: `tralbum_id`, `tralbum_type` (`a`/`t`), `band_id`, `item_title`,
     `band_name`, `item_art_url`, `added`, `purchased`, `price`, `currency`, …
   - Analogicznie `/api/fancollection/1/collection_items` (kolekcja).
3. „Już na wishliście” = porównanie `album_id`/`track_id` z audycji
   z `tralbum_id` + `tralbum_type`.

### Dodawanie / usuwanie (wymaga logowania) – podejrzane w Chrome
- `POST https://<subdomena-artysty>.bandcamp.com/collect_item_cb` – dodanie
- `POST https://<subdomena-artysty>.bandcamp.com/uncollect_item_cb` – usunięcie
- `application/x-www-form-urlencoded`, pola (potwierdzone dla `uncollect`):
  `fan_id`, `item_id` (= `album_id`), `item_type` (`album`; dla utworu
  prawdopodobnie `track`), `band_id`, `crumb`.
  `collect_item_cb` – pola przypuszczalnie identyczne (body zostało
  ukryte przez narzędzie; do potwierdzenia przy pierwszej implementacji).
- Odpowiedź: `{"ok":true}`.
- **Uwaga:** `item_type` tu to słowo `album`/`track`, a w API odczytu litera `a`/`t`.
- Wymagane ciasteczko sesji `identity`.
- `crumb` (token CSRF): na każdej stronie po zalogowaniu w
  `#js-crumbs-data[data-crumbs]` (JSON, klucze m.in. `collect_item_cb`,
  `uncollect_item_cb`, `fan_follow_band_cb`). Pobierać świeży przed wywołaniem.
  Z pamięci (nie testowane): przy przeterminowanym crumbie serwer zwraca
  błąd `invalid_crumb` z nowym tokenem → ponowić żądanie.

## Sesja zalogowanego fana (potwierdzone 2026-12-08 na telefonie)
`GET https://bandcamp.com/api/fan/2/collection_summary` z ciasteczkiem `identity`:
- bez sesji: HTTP 200, `{"error":true,"error_message":"must be logged in"}`
- z sesją: `{"fan_id":3179257,"collection_summary":{"fan_id":…,"username":"ammonium",
  "url":"https://bandcamp.com/ammonium","tralbum_lookup":{"a991827534":{"item_type":"a",
  "item_id":991827534,"band_id":…,"purchased":"07 Aug 2026 06:57:14 GMT"},…}}}`
  – `tralbum_lookup` = kupione pozycje (klucz `<a|t><item_id>`) → oznaczenie „już masz”.

`GET https://bandcamp.com/logout` → 303 na `https://bandcamp.com/`; kończy sesję
(potwierdzone w WebView 2026-12-08: po nim strona logowania pokazuje formularz).

Wartość `identity` jest stała dla konta – po wylogowaniu i ponownym logowaniu ta sama.

Ciasteczko `identity` jest HttpOnly i trwałe; WebView (Gecko) zapisuje je w
`<profil>/.mozilla/cookies.sqlite`, tabela `moz_cookies`.

## Zakup
Brak API. Otwierać `album_url` w przeglądarce / WebView – użytkownik kończy
płatność sam. Nie implementować płatności w aplikacji.

## Logowanie w aplikacji (plan)
WebView z `https://bandcamp.com/login` → przechwycenie ciasteczka `identity`.
Aplikacja nie dotyka hasła.
