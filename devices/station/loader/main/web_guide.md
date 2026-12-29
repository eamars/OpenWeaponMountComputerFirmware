# The Tab5's loader

This M5Stack Tab5 runs one application at a time, from its flash. The others are firmware files on its SD card, in the
folder `apps`. This is the loader: it lists them, takes new ones, and puts one in the flash and starts it. The
application there before is kept on the card, with its settings, so any change can be taken back.

Replies are JSON; one that is refused has `error`, which says what to do.

## See
- `GET /apps`: `in_use` (the application in the flash), `apps` (the others on the card), the card's room. `project` is
  what its build calls it: files of one `project` are versions of one application and share its settings.
- `GET /state`: what the loader is doing now and how far it is; `last`, when the last load failed, says why.

## Put an application on, and start it
1. `curl -T App.bin "http://HOST/apps/App.bin"`: the file onto the card. Its name, without `.bin`, is what the
   list calls it; one of that name is replaced. The reply has the file's `sha256`. Add `?sha256=<64 hex>` to have it
   refused if a byte differs; add `?load=1` to go straight on to step 2.
2. `curl -X POST "http://HOST/load?app=App"`: into the flash, and started. It takes some 3 s for each MB. Ask
   `GET /state` meanwhile. All went well when the loader stops answering: the Tab5 restarts into the application, which
   then answers at its own name (below), and at the same IP address. If it fails, the list is back, and `last` says why.

To go back: load the one from before in the same way. The reply to `/load` has its name on the card as `kept`; it may
differ from what it was called, as "App" and "App v2" are two versions.

The file is a whole firmware: partition table and application in one, for the ESP32-P4. `idf.py merge-bin` makes it,
`build/merged-binary.bin`. For the Planning station that is the file; for XiaomanHID it is `build/Xiaoman.bin`. A plain
application image (`build/<project>.bin`, what updates over the air use) is refused.

## Manage
- `POST /start`: starts the application in use. `POST /restart`: the loader again, with its list.
- `GET /apps/App.bin`: the file, to keep a copy.
- `POST /rename?app=App&to=Other name`: what the list calls it.
- `DELETE /apps/App.bin`: gone for good, so ask the person first. The application in use stays in the flash.
- `PUT /loader`: a new build of the loader itself (`build/owmc_loader.bin`). The Tab5 must stay on meanwhile (10 s).

In an address a space is `%20`. One request is served at a time; while a load or another transfer runs, others that need
the card get `503`: ask again in a few seconds.

## Come back here
This page is only there while the Tab5 shows its list of applications. The Tab5's number, NUMBER, is the same in all its
names. From the application, whatever its file is called, over the network:
- the Planning station (`project` OWMCStation): `POST http://owmc-station-NUMBER.local/api/v1/applications`
- XiaomanHID (`project` XiaomanTab5): `POST http://xiaoman-NUMBER.local/applications`

Then the loader is at `http://owmc-loader-NUMBER.local`, some 10 s later. With any other application a person opens the
list: the Tab5 switched on with a finger on its screen.
