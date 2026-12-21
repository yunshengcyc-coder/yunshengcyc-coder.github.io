(() => {
  "use strict";

  /* Click a figure image to view it at full size. */
  const images = Array.from(document.querySelectorAll("figure[data-lightbox] img"));
  if (!images.length) return;

  const box = document.createElement("div");
  box.className = "lightbox";
  box.setAttribute("role", "dialog");
  box.setAttribute("aria-modal", "true");
  box.setAttribute("aria-label", "图片预览");
  box.innerHTML = '<button class="lightbox-close" type="button" aria-label="关闭预览">×</button><img alt="">';
  document.body.appendChild(box);

  const full = box.querySelector("img");
  const closeBtn = box.querySelector(".lightbox-close");
  let previousFocus = null;

  const close = () => {
    box.classList.remove("open");
    document.body.style.overflow = "";
    if (previousFocus) previousFocus.focus();
  };

  const open = (img) => {
    previousFocus = document.activeElement;
    full.src = img.currentSrc || img.src;
    full.alt = img.alt || "";
    box.classList.add("open");
    document.body.style.overflow = "hidden";
    closeBtn.focus();
  };

  images.forEach((img) => {
    img.style.cursor = "zoom-in";
    img.title = "点击放大";
    img.addEventListener("click", () => open(img));
  });

  closeBtn.addEventListener("click", close);
  box.addEventListener("click", (e) => { if (e.target === box) close(); });
  document.addEventListener("keydown", (e) => {
    if (e.key === "Escape" && box.classList.contains("open")) close();
  });
})();
