/* Privileged Gecko component (system principal) loaded by Session::prepareWebEngine().
 *
 * Page JavaScript cannot see HttpOnly cookies such as Bandcamp's "identity", so the app
 * asks this component for them over the observer bridge:
 *   app -> "sailcamp:get-cookies"    => "sailcamp:cookies" {cookies: [...]}
 *   app -> "sailcamp:clear-cookies"  => removes *.bandcamp.com cookies, "sailcamp:cleared"
 * It also pushes "sailcamp:cookies" by itself when the identity cookie is set (login).
 * Written for Gecko ESR 91 (same idioms as embedlite's EmbedPrefService.js).
 */
const Ci = Components.interfaces;
const { ComponentUtils } = ChromeUtils.import("resource://gre/modules/ComponentUtils.jsm");
const { Services } = ChromeUtils.import("resource://gre/modules/Services.jsm");

function isBandcamp(host) {
  return host === "bandcamp.com" || host.endsWith(".bandcamp.com");
}

function SailcampCookies() {}

SailcampCookies.prototype = {
  classID: Components.ID("{c16278e9-8a8a-4418-bae6-d97d2ec3b318}"),

  _bandcampCookies() {
    return Services.cookies.cookies.filter(
      (c) => isBandcamp(c.host) && !(c.originAttributes && c.originAttributes.privateBrowsingId));
  },

  _report() {
    const cookies = this._bandcampCookies().map((c) => ({
      name: c.name,
      value: c.value,
      host: c.host,
      path: c.path,
      expiry: c.expiry,
      isSession: c.isSession,
      isSecure: c.isSecure,
      isHttpOnly: c.isHttpOnly,
    }));
    Services.obs.notifyObservers(null, "sailcamp:cookies", JSON.stringify({ cookies: cookies }));
  },

  _clear() {
    for (const c of this._bandcampCookies()) {
      Services.cookies.remove(c.host, c.name, c.path, c.originAttributes);
    }
    Services.obs.notifyObservers(null, "sailcamp:cleared", JSON.stringify({}));
  },

  observe(aSubject, aTopic, aData) {
    switch (aTopic) {
      case "app-startup":
        Services.obs.addObserver(this, "sailcamp:get-cookies", true);
        Services.obs.addObserver(this, "sailcamp:clear-cookies", true);
        Services.obs.addObserver(this, "cookie-changed", true);
        break;
      case "sailcamp:get-cookies":
        this._report();
        break;
      case "sailcamp:clear-cookies":
        this._clear();
        break;
      case "cookie-changed":
        if (aData === "added" || aData === "changed") {
          try {
            const c = aSubject.QueryInterface(Ci.nsICookie);
            if (c.name === "identity" && isBandcamp(c.host)) {
              this._report();
            }
          } catch (e) {
            // batch notifications carry an nsIArray, not a single cookie
          }
        }
        break;
    }
  },

  QueryInterface: ChromeUtils.generateQI([Ci.nsIObserver, Ci.nsISupportsWeakReference]),
};

this.NSGetFactory = ComponentUtils.generateNSGetFactory([SailcampCookies]);
