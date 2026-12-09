// Terminology
//
// user url: identifier of the page that has to be displayed in the viewer
//           and that is used as the hash component of the viewer URL. For
//           book resources the user url is {book}/{resource} .
//
// iframe url: the URL to be loaded in the viewer iframe.

let viewerState = {
  uiLanguage: 'en',
};

const FULL_ROOT_URL = `${window.location.origin}${root}`;

function dropUserLang(query) {
  const q = new URLSearchParams(query);
  q.delete('userlang');
  const pre = (query.startsWith('?') && q.size != 0 ? '?' : '');
  return pre + q.toString();
}

function userUrl2IframeUrl(url) {
  if ( url == '' ) {
    return blankPageUrl;
  }

  if ( url.startsWith('search?') ) {
    const q = new URLSearchParams(url.slice("search?".length));
    q.set('userlang', viewerState.uiLanguage);
    return `${root}/search?${q.toString()}`;
  }

  return `${root}/content/${url}`;
}

function getBookFromUserUrl(url) {
  if ( url == '' ) {
    return null;
  }

  if ( url.startsWith('search?') ) {
    const p = new URLSearchParams(url.slice("search?".length));
    return p.get('books.name') || p.get('content');
  }
  return url.split('/')[0];
}

let currentBook = null;
let currentBookTitle = null;

const bookUIGroup = document.getElementById('kiwix_serve_taskbar_book_ui_group');
const homeButton = document.getElementById('kiwix_serve_taskbar_home_button');
const contentIframe = document.getElementById('content_iframe');


function gotoMainPageOfCurrentBook() {
  location.hash = currentBook + '/';
}

function gotoUrl(url) {
  contentIframe.src = root + url;
}

function gotoRandomPage() {
  gotoUrl(`/random?content=${currentBook}`);
}

// URI-encodes only the specified special symbols (note, however, that '%' is
// always considered a special symbol).
function quasiUriEncode(s, specialSymbols) {
  if ( specialSymbols.match(/[A-Za-z0-9]/) ) {
    throw "Alphanumeric symbols cannot be special";
  }

  // Set's guarantee of iterating in insertion order ensures that
  // all %s in s will be encoded first.
  for ( const c of new Set('%' + specialSymbols) ) {
    s = s.replaceAll(c, encodeURIComponent(c));
  }

  return s;
}

function showSpinner() {
  const loader = document.getElementById("kiwix__loader");
  loader.style.display = "flex";
}

function performSearch() {
  const searchbox = document.getElementById('kiwixsearchbox');
  if (!searchbox.value.trim()) { return;}
  const q = encodeURIComponent(searchbox.value);

  showSpinner();

  gotoUrl(`/search?books.name=${currentBook}&pattern=${q}&userlang=${viewerState.uiLanguage}`);
}

function makeJSLink(jsCodeString, linkText, linkAttr="") {
  // Values of the href attribute are assumed by the browser to be
  // fully URI-encoded (no matter what the scheme is). Therefore, in
  // order to prevent the browser from decoding any URI-encoded parts
  // in the JS code we have to URI-encode a second time.
  // (see https://stackoverflow.com/questions/33721510)
  const uriEncodedJSCode = encodeURIComponent(jsCodeString);
  const linkPlainText = htmlDecode(linkText, "text/html");
  linkAttr += ` href="javascript:${uriEncodedJSCode}"`;
  linkAttr += ` title="${linkPlainText}"`;
  return `<a ${linkAttr}>${linkText}</a>`;
}

function suggestionsApiURL()
{
  const uriEncodedBookName = encodeURIComponent(currentBook);
  const userLang = viewerState.uiLanguage;
  return `${root}/suggest?userlang=${userLang}&content=${uriEncodedBookName}`;
}

function setTitle(element, text) {
  if ( element ) {
    element.title = text;
    if ( element.hasAttribute("aria-label") ) {
      element.setAttribute("aria-label", text);
    }
  }
}

function setCurrentBook(book, title) {
  currentBook = book;
  currentBookTitle = title;
  setTitle(homeButton, $t("home-button-text", {BOOK_TITLE: title}));
  // `title` is untrusted book metadata (fetched from `./raw/<book>/meta/Title`);
  // assign it via `textContent`, like `setTitle()` above does for the same
  // value, instead of interpolating it into markup passed to `innerHTML`.
  homeButton.innerHTML = '<button></button>';
  homeButton.querySelector('button').textContent = title;
  bookUIGroup.style.display = 'inline';
  updateSearchBoxForBookChange();
}

function noCurrentBook() {
  currentBook = null;
  currentBookTitle = null;
  bookUIGroup.style.display = 'none';
  updateSearchBoxForBookChange();
}

function updateCurrentBookIfNeeded(userUrl) {
  const book = getBookFromUserUrl(userUrl);
  if ( currentBook != book ) {
    updateCurrentBook(book);
  }
}

function updateCurrentBook(book) {
  if ( book == null ) {
    noCurrentBook();
  } else {
    fetch(`./raw/${book}/meta/Title`).then(async (resp) => {
      if ( resp.ok ) {
        setCurrentBook(book, await resp.text());
      } else {
        noCurrentBook();
      }
    }).catch((err) => {
      console.log("Error fetching book title: " + err);
      noCurrentBook();
    });
  }
}

function iframeUrl2UserUrl(url, query) {
  if ( url == blankPageUrl ) {
    return '';
  }

  if ( url == `${root}/search` ) {
    return `search${dropUserLang(query)}`;
  }

  url = url.slice(root.length);

  return url.split('/').slice(2).join('/');
}

function getSearchPattern() {
  const url = window.location.hash.slice(1);
  if ( url.startsWith('search?') ) {
    const p = new URLSearchParams(url.slice("search?".length));
    return p.get("pattern");
  }
  return null;
}


let autoCompleteJS = null;

function closeSuggestions() {
  if ( autoCompleteJS ) {
    autoCompleteJS.close();
  }
}

function updateSearchBoxForLocationChange() {
  closeSuggestions();
  document.getElementById("kiwixsearchbox").value = getSearchPattern();
}

function updateSearchBoxForBookChange() {
  const searchbox = document.getElementById('kiwixsearchbox');
  const kiwixSearchFormWrapper = document.querySelector('.kiwix_searchform');
  if ( currentBookTitle ) {
    searchbox.title = $t("searchbox-tooltip", {BOOK_TITLE : currentBookTitle});
    searchbox.placeholder = searchbox.title;
    searchbox.setAttribute("aria-label", searchbox.title);
    kiwixSearchFormWrapper.style.display = 'inline';
  } else {
    kiwixSearchFormWrapper.style.display = 'none';
  }
}

let previousScrollTop = Infinity;

function updateToolbarVisibilityState() {
  const iframeDoc = contentIframe.contentDocument;
  const st = iframeDoc.documentElement.scrollTop || iframeDoc.body.scrollTop;
  if ( Math.abs(previousScrollTop - st) <= 5 )
      return;

  const kiwixToolBar = document.querySelector('#kiwixtoolbar');

  if (st > previousScrollTop) {
      kiwixToolBar.style.position = 'fixed';
      kiwixToolBar.style.top = '-100%';
  } else {
      kiwixToolBar.style.position = 'static';
      kiwixToolBar.style.top = '0';
  }

  previousScrollTop = st;
}


function setIframeUrl(path) {
  try {
    // Don't do anything if we are already at the requested URL.
    // This is needed to break the infinite ping-pong played by
    // handle_location_hash_change() and handle_content_url_change()
    // (when either top-window or content window/iframe URL changes the other
    // one is updated too).
    if ( path == contentIframe.contentWindow.location.pathname )
      return;
  } catch ( error ) {
    // This happens in Firefox when a PDF file is displayed in the iframe
    // (sandboxing of the iframe content and cross-origin mismatch with the
    // builtin PDF viewer result in preventing access to the attributes of
    // contentIframe.contentWindow.location).
    // Fall through and load the requested URL.
  }
  contentIframe.contentWindow.location.replace(path);
}

function handle_location_hash_change() {
  const hash = window.location.hash.slice(1);
  console.log("handle_location_hash_change: " + hash);
  updateCurrentBookIfNeeded(hash);
  setIframeUrl(userUrl2IframeUrl(hash));
  updateSearchBoxForLocationChange();
  previousScrollTop = Infinity;
  history.replaceState(viewerState, null);
}

function translateErrorPageIfNeeded() {
  translatePageInWindow(contentIframe.contentWindow);
}


let iframeLocationHref = null;
let iframeTitleObserver = null;

function observeIframeTitle() {
  if (iframeTitleObserver) {
    iframeTitleObserver.disconnect();
  }

  const iframeDocument = contentIframe.contentDocument;
  if (!iframeDocument) {
    return;
  }

  const updateViewerTitle = () => {
    document.title = iframeDocument.title;
  };
  updateViewerTitle();

  iframeTitleObserver = new MutationObserver(updateViewerTitle);
  iframeTitleObserver.observe(iframeDocument.head || iframeDocument.documentElement, {
    childList: true,
    characterData: true,
    subtree: true,
  });
}

////////////////////////////////////////////////////////////////////////////////
// Content favicon
////////////////////////////////////////////////////////////////////////////////

// The rel words identifying the icon links that are mirrored from the content
// page into the viewer page.
const CONTENT_ICON_RELS = [
  'icon',
  'apple-touch-icon',
  'apple-touch-icon-precomposed',
];

// Returns the CONTENT_ICON_RELS word of a link, or null if it is not an icon.
// rel is a space-separated list of words in any order ("shortcut icon",
// "icon shortcut", "alternate icon"...), matched case-insensitively.
function iconRelOf(link) {
  const relWords = (link.getAttribute('rel') || '').toLowerCase().split(/\s+/);
  return relWords.find(word => CONTENT_ICON_RELS.includes(word)) || null;
}

let iframeIconObserver = null;
// Key of the applied icons: their book and, for each icon, its rel, href, type
// and sizes. Two calls with the same key would produce the same links.
let appliedIconsKey = null;
let appliedIconBook = null;

let hiddenDefaultIcons = null;

function hideDefaultIcons() {
  if ( hiddenDefaultIcons ) {
    return;
  }
  hiddenDefaultIcons = Array.from(
    document.querySelectorAll('link[rel]:not([data-kiwix-content-icon])')
  ).filter(link => iconRelOf(link) !== null);
  hiddenDefaultIcons.forEach(link => link.remove());
}

function restoreDefaultIcons() {
  if ( !hiddenDefaultIcons ) {
    return;
  }
  hiddenDefaultIcons.forEach(link => document.head.appendChild(link));
  hiddenDefaultIcons = null;
}

function removeAppliedIcons() {
  document.querySelectorAll('link[data-kiwix-content-icon]').forEach(link => link.remove());
  appliedIconsKey = null;
  appliedIconBook = null;
  restoreDefaultIcons();
}

function applyIcons(icons, book) {
  const key = JSON.stringify([
    book,
    icons.map(icon => [icon.rel || 'icon', icon.href, icon.type || null, icon.sizes || null]),
  ]);
  if ( key == appliedIconsKey ) {
    return;
  }
  removeAppliedIcons();
  if ( icons.length == 0 ) {
    return;
  }
  hideDefaultIcons();
  for ( const icon of icons ) {
    const link = document.createElement('link');
    link.setAttribute('rel', icon.rel || 'icon');
    link.setAttribute('href', icon.href);
    link.setAttribute('data-kiwix-content-icon', '');
    if ( icon.type ) {
      link.setAttribute('type', icon.type);
    }
    if ( icon.sizes ) {
      link.setAttribute('sizes', icon.sizes);
    }
    document.head.appendChild(link);
  }
  appliedIconsKey = key;
  appliedIconBook = book;
}

function contentIconsOf(iframeDocument) {
  const icons = [];
  for ( const link of iframeDocument.querySelectorAll('link[rel][href]') ) {
    const rel = iconRelOf(link);
    const hrefAttribute = link.getAttribute('href');
    if ( !rel || !hrefAttribute ) {
      continue;
    }
    let href;
    try {
      // Icon hrefs are usually relative to the page inside the ZIM, so they
      // have to be made absolute before being moved into the viewer document.
      const absoluteUrl = new URL(hrefAttribute, iframeDocument.baseURI);
      // Only icons served by kiwix-serve can be displayed: the ones pointing
      // to the original website are not available offline and are blocked by
      // the Content-Security-Policy of the viewer page.
      if ( absoluteUrl.protocol != 'data:' &&
           !absoluteUrl.href.startsWith(`${FULL_ROOT_URL}/content/`) ) {
        continue;
      }
      href = absoluteUrl.href;
    } catch ( error ) {
      continue;
    }
    icons.push({
      rel: rel,
      href: href,
      type: link.getAttribute('type'),
      sizes: link.getAttribute('sizes'),
    });
  }
  return icons;
}

// The book is taken from the URL of the page that was just loaded rather
// than from currentBook, which is only updated once the book title has been
// fetched asynchronously and may still refer to the previous book.
function contentBookOf(iframeDocument) {
  const url = iframeDocument.location.href;

  // On a search page the book is given by the books.name (or content)
  // parameter. A search across all books gives no book.
  const searchPrefix = `${FULL_ROOT_URL}/search?`;
  if ( url.startsWith(searchPrefix) ) {
    const query = url.slice(searchPrefix.length).split('#')[0];
    return getBookFromUserUrl(`search?${query}`);
  }

  const contentPrefix = `${FULL_ROOT_URL}/content/`;
  if ( !url.startsWith(contentPrefix) ) {
    return null;
  }
  const encodedBook = url.slice(contentPrefix.length).split(/[/?#]/)[0];
  if ( !encodedBook ) {
    return null;
  }
  try {
    // Decoded, like the book names read from search URLs.
    return decodeURIComponent(encodedBook);
  } catch ( error ) {
    return null;
  }
}

// Books whose illustration availability has already been checked, so that
// the server is queried at most once per book.
const bookIllustrationChecks = new Map();

function bookIllustrationUrl(book) {
  return `${FULL_ROOT_URL}/raw/${encodeURIComponent(book)}/meta/Illustration_48x48@1`;
}

function hasBookIllustration(book) {
  if ( !bookIllustrationChecks.has(book) ) {
    const check = fetch(bookIllustrationUrl(book), { method: 'HEAD' })
                  .then(response => response.ok)
                  .catch(() => false);
    bookIllustrationChecks.set(book, check);
  }
  return bookIllustrationChecks.get(book);
}

function updateViewerIcon() {
  const iframeDocument = contentIframe.contentDocument;
  if ( !iframeDocument ) {
    return;
  }

  const book = contentBookOf(iframeDocument);
  const contentIcons = contentIconsOf(iframeDocument);
  if ( contentIcons.length > 0 ) {
    applyIcons(contentIcons, book);
    return;
  }

  if ( book && appliedIconBook == book ) {
    // This page has no icon of its own, but an icon (the one of a previous
    // page or the book illustration) is already applied for this book: keep it.
    return;
  }

  if ( !book ) {
    // Fall back to the default icons declared in viewer.html
    removeAppliedIcons();
    return;
  }

  // Fall back to the book illustration, or to the default icons declared in
  // viewer.html if the book has none.
  hasBookIllustration(book).then(hasIllustration => {
    if ( contentIframe.contentDocument != iframeDocument ||
         contentIconsOf(iframeDocument).length > 0 ) {
      // Another page has been loaded in the meantime, or the page has added
      // its own icon while the request was pending.
      return;
    }
    if ( hasIllustration ) {
      applyIcons([{
        href: bookIllustrationUrl(book),
        type: 'image/png',
        sizes: '48x48',
      }], book);
    } else {
      removeAppliedIcons();
    }
  });
}

function observeIframeIcon() {
  if ( iframeIconObserver ) {
    iframeIconObserver.disconnect();
  }

  const iframeDocument = contentIframe.contentDocument;
  if ( !iframeDocument ) {
    return;
  }

  updateViewerIcon();

  iframeIconObserver = new MutationObserver(updateViewerIcon);
  iframeIconObserver.observe(iframeDocument.head || iframeDocument.documentElement, {
    childList: true,
    subtree: true,
    attributes: true,
    attributeFilter: ['href', 'rel'],
  });
}

function handle_content_url_change() {
  const iframeLocation = contentIframe.contentWindow.location;

  if ( iframeLocationHref == iframeLocation.href ||
       !iframeLocation.pathname.startsWith(root + '/content/') )
    return;

  iframeLocationHref = iframeLocation.href;
  console.log('handle_content_url_change: ' + iframeLocation.href);
  document.title = contentIframe.contentDocument.title;
  const iframeContentUrl = iframeLocation.pathname + iframeLocation.hash;
  const iframeContentQuery = iframeLocation.search;
  const newHash = iframeUrl2UserUrl(iframeContentUrl, iframeContentQuery);
  history.replaceState(viewerState, null, makeURL(location.search, newHash));
  updateCurrentBookIfNeeded(newHash);
};

////////////////////////////////////////////////////////////////////////////////
// External link blocking
////////////////////////////////////////////////////////////////////////////////

function matchingAncestorElement(el, context, selector) {
  while (el && el.matches && el !== context) {
    if ( el.matches(selector) )
      return el;
    el = el.parentElement;
  }
  return null;
}

const block_path = `${root}/catch/external`;

function blockLink(url) {
  return viewerSettings.linkBlockingEnabled
       ? block_path + "?source=" + encodeURIComponent(url)
       : url;
}

function urlMustBeHandledByAnExternalApp(url) {
  const WHITELISTED_URL_SCHEMATA = ['http:', 'https:', 'about:', 'javascript:'];

  return WHITELISTED_URL_SCHEMATA.indexOf(url.protocol) == -1;
}

function isExternalUrl(url) {
  if ( url.startsWith(window.location.origin) )
    return false;

  return url.startsWith("//")
      || url.startsWith("http:")
      || url.startsWith("https:");
}

function getRealHref(target) {
  // In case of wombat in the middle, wombat will rewrite the href value to the original url (external link)
  // This is not what we want. Let's ask wombat to not rewrite href
  const old_no_rewrite = target._no_rewrite;
  target._no_rewrite = true;
  const target_href = target.href;
  target._no_rewrite = old_no_rewrite;
  return target_href;
}

function setHrefAvoidingWombatRewriting(target, url) {
  const old_no_rewrite = target._no_rewrite;
  target._no_rewrite = true;
  target.setAttribute("href", url);
  target._no_rewrite = old_no_rewrite;
}

function linkShouldBeOpenedInANewWindow(linkElement, mouseEvent) {
  return linkElement.getAttribute("target") == "_blank"
      || mouseEvent.ctrlKey
      || mouseEvent.shiftKey
      || mouseEvent.metaKey /* on Macs */;
}

function goingToOpenALinkToAnUndisplayableResource(url) {
  return !navigator.pdfViewerEnabled && url.pathname.endsWith('.pdf');
}

function onClickEvent(e) {
  const iframeDocument = contentIframe.contentDocument;
  const target = matchingAncestorElement(e.target, iframeDocument, "a");
  if (target !== null && "href" in target) {
    const target_href = getRealHref(target);
    const target_url = new URL(target_href, iframeDocument.location);
    if ( target_url.href.startsWith(`${FULL_ROOT_URL}/viewer#`) &&
         !linkShouldBeOpenedInANewWindow(target, e) ) {
      contentIframe.contentWindow.parent.location = target_url;
      e.preventDefault();
      return;
    }
    const isExternalAppUrl = urlMustBeHandledByAnExternalApp(target_url);
    if ( (isExternalAppUrl && !viewerSettings.linkBlockingEnabled)
         || goingToOpenALinkToAnUndisplayableResource(target_url) ) {
        target.setAttribute("target", "_blank");
    }

    if (isExternalAppUrl || isExternalUrl(target_href)) {
      const possiblyBlockedLink = blockLink(target_href);
      if ( linkShouldBeOpenedInANewWindow(target, e) ) {
        // The link will be loaded in a new tab/window - update the link
        // and let the browser handle the rest.
        setHrefAvoidingWombatRewriting(target, possiblyBlockedLink);
      } else {
        // Load the external URL in the viewer window (rather than iframe)
        contentIframe.contentWindow.parent.location = possiblyBlockedLink;
        e.preventDefault();
      }
    }
  }
}

// helper for enabling IE 8 event bindings
function addEventHandler(el, eventType, handler) {
  if (el.attachEvent)
    el.attachEvent('on'+eventType, handler);
  else
    el.addEventListener(eventType, handler);
}

function setupEventHandler(context, selector, eventType, callback) {
  addEventHandler(context, eventType, function(e) {
    const eventElement = e.target || e.srcElement;
    const el = matchingAncestorElement(eventElement, context, selector);
    if (el)
      callback.call(el, e);
  });
}

// matches polyfill
this.Element && function(ElementPrototype) {
    ElementPrototype.matches = ElementPrototype.matches ||
    ElementPrototype.matchesSelector ||
    ElementPrototype.webkitMatchesSelector ||
    ElementPrototype.msMatchesSelector ||
    function(selector) {
        var node = this, nodes = (node.parentNode || node.document).querySelectorAll(selector), i = -1;
        while (nodes[++i] && nodes[i] != node);
        return !!nodes[i];
    }
}(Element.prototype);

////////////////////////////////////////////////////////////////////////////////
// End of external link blocking
////////////////////////////////////////////////////////////////////////////////

const internalUrlPrefix = `${FULL_ROOT_URL}/content/`;

function setup_chaperon_mode() {
  setupEventHandler(contentIframe.contentDocument, 'a', 'click', onClickEvent);
  const links = contentIframe.contentDocument.getElementsByTagName('a');
  for ( const a of links ) {
    // XXX: wombat's possible involvement with href not taken into account
    if ( a.hasAttribute('href') && a.href.startsWith(internalUrlPrefix) ) {
      const userUrl = a.href.substr(internalUrlPrefix.length);
      a.href = `${root}/viewer#${userUrl}`;
    }
  }
}

function on_content_load() {
  const loader = document.getElementById("kiwix__loader");

  contentIframe.classList.remove("hidden");
  loader.style.display = "none";
  contentIframe.contentWindow.onhashchange = handle_content_url_change;
  setInterval(handle_content_url_change, 100);
  observeIframeTitle();
  observeIframeIcon();
  setup_chaperon_mode();
}

function htmlDecode(input) {
    var doc = new DOMParser().parseFromString(input, "text/html");
    return doc.documentElement.textContent;
}

function setupAutoHidingOfTheToolbar() {
  setInterval(updateToolbarVisibilityState, 250);
}

function setupSuggestions() {
  const kiwixSearchBox = document.querySelector('#kiwixsearchbox');
  const kiwixSearchFormWrapper = document.querySelector('.kiwix_searchform');

  autoCompleteJS = new autoComplete(
    {
      selector: "#kiwixsearchbox",
      placeHolder: kiwixSearchBox.title,
      threshold: 1,
      debounce: 300,
      data : {
        src: async (query) => {
          try {
            // Fetch Data from external Source
            const source = await fetch(`${suggestionsApiURL()}&term=${encodeURIComponent(query)}`);
            const data = await source.json();
            return data;
          } catch (error) {
            return error;
          }
        },
        keys: ['label'],
      },
      submit: true,
      searchEngine: (query, record) => {
        // We accept all records
        return true;
      },
      resultsList: {
        noResults: true,
        // We must display 10 results (requested) + 1 potential link to do a full text search.
        maxResults: 11,
      },
      resultItem: {
        element: (item, data) => {
          const uriEncodedBookName = encodeURIComponent(currentBook);
          let url;
          if (data.value.kind == "path") {
            // The double quote and backslash symbols are included in the list
            // of special symbols to URI-encode so that the resulting URL can
            // be safely quoted inside a dynamically executed piece of
            // Javascript code a few lines later.
            const path = htmlDecode(data.value.path);
            const quasiUriEncodedPath = quasiUriEncode(path, '#?"\\');
            url = `/content/${uriEncodedBookName}/${quasiUriEncodedPath}`;
          } else {
            const pattern = encodeURIComponent(htmlDecode(data.value.value));
            url = `/search?content=${uriEncodedBookName}&pattern=${pattern}`;
          }
          // url can't contain any double quote and/or backslash symbols
          // since they should have been URI-encoded. Therefore putting it
          // inside double quotes should result in valid javascript.
          const jsAction = data.value.kind == "path"
            ? `gotoUrl("${url}")`
            : `showSpinner(); gotoUrl("${url}")`;
          const linkText = htmlDecode(data.value.label);
          item.innerHTML = makeJSLink(jsAction, linkText, 'class="suggest"');
        },
        highlight: "autoComplete_highlight",
        selected: "autoComplete_selected"
      }
    }
  );

  document.querySelector('#kiwixsearchform').addEventListener('submit', function(event) {
    closeSuggestions();
    try {
      const selectedElem = document.querySelector('.autoComplete_selected > a');
      if (selectedElem) {
        event.preventDefault();
        selectedElem.click();
      }
    } catch (err) {}
  });

  kiwixSearchBox.addEventListener('focus', () => {
      kiwixSearchFormWrapper.classList.add('full_width');
      document.querySelector('label[for="kiwix_button_show_toggle"]').classList.add('searching');
      document.querySelector('.kiwix_button_cont').classList.add('searching');
  });
  kiwixSearchBox.addEventListener('blur', () => {
      kiwixSearchFormWrapper.classList.remove('full_width');
      document.querySelector('label[for="kiwix_button_show_toggle"]').classList.remove('searching');
      document.querySelector('.kiwix_button_cont').classList.remove('searching');
  });
}

function makeURL(search, hash) {
  let url = location.origin + location.pathname;
  if (search != "") {
    url += (search[0] == '?' ? search : '?' + search);
  }

  url += (hash[0] == '#' ? hash : '#' + hash);
  return url;
}

function updateUILanguageSelector(userLang) {
  console.log(`updateUILanguageSelector(${userLang})`);
  const languageSelector = document.getElementById("ui_language");
  for (const opt of languageSelector.children ) {
    if ( opt.value == userLang ) {
      opt.selected = true;
    }
  }
}

function handle_history_state_change(event) {
  console.log(`handle_history_state_change`);
  if ( event.state ) {
    viewerState = event.state;
    updateUILanguageSelector(viewerState.uiLanguage);
    setUserLanguage(viewerState.uiLanguage, updateUIText);
  }
}

function changeUILanguage() {
  window.modalUILanguageSelector.close();
  const s = document.getElementById("ui_language");
  const lang = s.options[s.selectedIndex].value;
  viewerState.uiLanguage = lang;
  setUserLanguage(lang, () => {
    updateUIText();
    translateErrorPageIfNeeded();
    history.pushState(viewerState, null);
  });
}

function setupViewer() {
  // Defer the call of handle_visual_viewport_change() until after the
  // presence or absence of the taskbar as determined by this function
  // has been settled.


  const kiwixToolBarWrapper = document.getElementById('kiwixtoolbarwrapper');
  if ( ! viewerSettings.toolbarEnabled ) {
    finishViewerSetup();
    return;
  }

  const lang = getUserLanguage();
  setUserLanguage(lang, finishViewerSetupOnceTranslationsAreLoaded);
  viewerState.uiLanguage = lang;
  const cleanedUpQuery = dropUserLang(window.location.search);
  const rewrittenURL = makeURL(cleanedUpQuery, location.hash);
  history.replaceState(viewerState, null, rewrittenURL);

  kiwixToolBarWrapper.style.display = 'block';
  if ( ! viewerSettings.libraryButtonEnabled ) {
    document.getElementById("kiwix_serve_taskbar_library_button").remove();
  }

  initUILanguageSelector(viewerState.uiLanguage, changeUILanguage);
  setupSuggestions();

  // cybook hack
  if (navigator.userAgent.indexOf("bookeen/cybook") != -1) {
      document.querySelector('html').classList.add('cybook');
  }

  if (document.body.clientWidth < 520) {
    setupAutoHidingOfTheToolbar();
  }
}

function updateUIText() {
  currentBook = getBookFromUserUrl(location.hash.slice(1));
  updateCurrentBook(currentBook);

  setTitle(document.getElementById("kiwix_serve_taskbar_library_button"),
           $t("library-button-text"));

  setTitle(document.getElementById("kiwix_serve_taskbar_random_button"),
           $t("random-page-button-text"));

  // Add translation for loading text as soon as translations are available
  const loadingTextElement = document.getElementById("kiwix__loading_text");
  if (loadingTextElement) {
    loadingTextElement.textContent = $t("text-loading-content");
  }
}

function finishViewerSetupOnceTranslationsAreLoaded()
{
  updateUIText();
  finishViewerSetup();
}

function finishViewerSetup()
{
  handle_location_hash_change();

  window.onhashchange = handle_location_hash_change;
  window.onpopstate = handle_history_state_change;
}
