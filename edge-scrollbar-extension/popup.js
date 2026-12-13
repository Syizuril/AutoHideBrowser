(() => {
  "use strict";

  const chkGlobal = document.getElementById("chkGlobal");
  const chkSite = document.getElementById("chkSite");
  const hostLabel = document.getElementById("hostLabel");

  let currentHost = "";

  function updateUi(enabled, disabledHosts) {
    chkGlobal.checked = enabled !== false;
    const list = Array.isArray(disabledHosts) ? disabledHosts : [];
    if (currentHost) {
      chkSite.disabled = !chkGlobal.checked;
      chkSite.checked = !list.includes(currentHost);
      hostLabel.textContent = `Site: ${currentHost}`;
    } else {
      chkSite.disabled = true;
      chkSite.checked = false;
      hostLabel.textContent = "Site controls unavailable on browser internal pages.";
    }
  }

  chrome.tabs.query({ active: true, currentWindow: true }, (tabs) => {
    const url = tabs?.[0]?.url || "";
    try {
      const parsed = new URL(url);
      if (parsed.protocol === "http:" || parsed.protocol === "https:") {
        currentHost = parsed.hostname;
      }
    } catch {
      currentHost = "";
    }

    chrome.storage.local.get({ enabled: true, disabledHosts: [] }, (res) => {
      updateUi(res.enabled, res.disabledHosts);
    });
  });

  chkGlobal.addEventListener("change", () => {
    chrome.storage.local.get({ disabledHosts: [] }, (res) => {
      const enabled = chkGlobal.checked;
      chrome.storage.local.set({ enabled }, () => {
        updateUi(enabled, res.disabledHosts);
      });
    });
  });

  chkSite.addEventListener("change", () => {
    if (!currentHost) return;
    chrome.storage.local.get({ enabled: true, disabledHosts: [] }, (res) => {
      let list = Array.isArray(res.disabledHosts) ? [...res.disabledHosts] : [];
      if (chkSite.checked) {
        list = list.filter((h) => h !== currentHost);
      } else if (!list.includes(currentHost)) {
        list.push(currentHost);
      }
      chrome.storage.local.set({ disabledHosts: list }, () => {
        updateUi(res.enabled, list);
      });
    });
  });
})();
