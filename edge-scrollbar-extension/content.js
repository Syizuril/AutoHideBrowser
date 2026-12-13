(() => {
  "use strict";

  const HIDE_DELAY_MS = 1200;
  const EDGE_HOVER_PX = 20;
  const CONTAINER_HOVER_PX = 18;
  const MOUSEMOVE_THROTTLE_MS = 50;

  let globalEnabled = true;
  let disabledHosts = [];
  let lastMouseCheck = 0;

  const timers = new WeakMap();
  const rootTimerKey = {};

  function getHost() {
    try {
      return window.location.hostname || "";
    } catch {
      return "";
    }
  }

  function isEnabledForPage() {
    if (!globalEnabled) return false;
    const host = getHost();
    return !host || !disabledHosts.includes(host);
  }

  function syncDisabledClass() {
    const root = document.documentElement;
    if (!root) return;
    if (isEnabledForPage()) {
      root.classList.remove("ahb-sb-disabled");
    } else {
      root.classList.add("ahb-sb-disabled");
      root.classList.remove("ahb-sb-active");
    }
  }

  function loadSettings() {
    if (!chrome?.storage?.local) return;
    chrome.storage.local.get({ enabled: true, disabledHosts: [] }, (res) => {
      globalEnabled = res.enabled !== false;
      disabledHosts = Array.isArray(res.disabledHosts) ? res.disabledHosts : [];
      syncDisabledClass();
    });
  }

  if (chrome?.storage?.onChanged) {
    chrome.storage.onChanged.addListener((changes, area) => {
      if (area !== "local") return;
      if (changes.enabled) {
        globalEnabled = changes.enabled.newValue !== false;
      }
      if (changes.disabledHosts) {
        disabledHosts = Array.isArray(changes.disabledHosts.newValue)
          ? changes.disabledHosts.newValue
          : [];
      }
      syncDisabledClass();
    });
  }

  function activateRoot() {
    if (!isEnabledForPage()) return;
    const root = document.documentElement;
    if (!root) return;

    root.classList.add("ahb-sb-active");
    const prev = timers.get(rootTimerKey);
    if (prev) clearTimeout(prev);

    timers.set(
      rootTimerKey,
      setTimeout(() => {
        root.classList.remove("ahb-sb-active");
      }, HIDE_DELAY_MS)
    );
  }

  function activateElement(el) {
    if (!isEnabledForPage()) return;
    if (!el || el === document || el === window) {
      activateRoot();
      return;
    }

    if (el === document.documentElement || el === document.body) {
      activateRoot();
      return;
    }

    if (!(el instanceof Element)) return;

    el.setAttribute("data-ahb-sb", "1");
    const prev = timers.get(el);
    if (prev) clearTimeout(prev);

    timers.set(
      el,
      setTimeout(() => {
        el.removeAttribute("data-ahb-sb");
      }, HIDE_DELAY_MS)
    );
  }

  function isScrollableY(el) {
    if (!(el instanceof Element)) return false;
    if (el.scrollHeight <= el.clientHeight + 2) return false;
    const ov = getComputedStyle(el).overflowY;
    return ov === "auto" || ov === "scroll" || ov === "overlay";
  }

  function isScrollableX(el) {
    if (!(el instanceof Element)) return false;
    if (el.scrollWidth <= el.clientWidth + 2) return false;
    const ov = getComputedStyle(el).overflowX;
    return ov === "auto" || ov === "scroll" || ov === "overlay";
  }

  function findScrollableContainerNearEdge(target, clientX, clientY) {
    let cur = target instanceof Element ? target : null;
    let depth = 0;
    while (cur && depth < 14) {
      if (cur === document.documentElement || cur === document.body) {
        break;
      }

      const rect = cur.getBoundingClientRect();
      const nearRight =
        isScrollableY(cur) &&
        rect.right - clientX >= -2 &&
        rect.right - clientX <= CONTAINER_HOVER_PX;
      const nearBottom =
        isScrollableX(cur) &&
        rect.bottom - clientY >= -2 &&
        rect.bottom - clientY <= CONTAINER_HOVER_PX;

      if (nearRight || nearBottom) {
        return cur;
      }

      cur = cur.parentElement;
      depth++;
    }
    return null;
  }

  function findNearestScrollableAncestor(target) {
    let cur = target instanceof Element ? target : null;
    let depth = 0;
    while (cur && depth < 16) {
      if (cur === document.documentElement || cur === document.body) {
        return document.documentElement;
      }
      if (isScrollableY(cur) || isScrollableX(cur)) {
        return cur;
      }
      cur = cur.parentElement;
      depth++;
    }
    return document.documentElement;
  }

  window.addEventListener(
    "scroll",
    (e) => {
      if (!isEnabledForPage()) return;
      if (e.target === document || e.target === document.documentElement || e.target === document.body) {
        activateRoot();
      } else {
        activateElement(e.target);
      }
    },
    { capture: true, passive: true }
  );

  window.addEventListener(
    "wheel",
    (e) => {
      if (!isEnabledForPage()) return;
      const scrollable = findNearestScrollableAncestor(e.target);
      activateElement(scrollable);
    },
    { capture: true, passive: true }
  );

  window.addEventListener(
    "mousemove",
    (e) => {
      if (!isEnabledForPage()) return;
      const now = Date.now();
      if (now - lastMouseCheck < MOUSEMOVE_THROTTLE_MS) return;
      lastMouseCheck = now;

      const nearViewportRight = window.innerWidth - e.clientX <= EDGE_HOVER_PX;
      const nearViewportBottom = window.innerHeight - e.clientY <= EDGE_HOVER_PX;

      if (nearViewportRight || nearViewportBottom) {
        activateRoot();
      }

      const container = findScrollableContainerNearEdge(e.target, e.clientX, e.clientY);
      if (container) {
        activateElement(container);
      }
    },
    { capture: true, passive: true }
  );

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", syncDisabledClass, { once: true });
  }
  loadSettings();
})();
