(() => {
  "use strict";

  /* reveal on scroll */
  const revealEls = document.querySelectorAll(".reveal");
  if ("IntersectionObserver" in window && revealEls.length) {
    const io = new IntersectionObserver((entries) => {
      entries.forEach((entry) => {
        if (entry.isIntersecting) {
          entry.target.classList.add("in");
          io.unobserve(entry.target);
        }
      });
    }, { rootMargin: "0px 0px -8% 0px", threshold: 0.08 });
    revealEls.forEach((el) => io.observe(el));
  } else {
    revealEls.forEach((el) => el.classList.add("in"));
  }

  /* back to top */
  const toTop = document.querySelector(".to-top");
  if (toTop) {
    const onScroll = () => toTop.classList.toggle("show", window.scrollY > 600);
    window.addEventListener("scroll", onScroll, { passive: true });
    onScroll();
    toTop.addEventListener("click", () => window.scrollTo({ top: 0, behavior: "smooth" }));
  }

  /* copy project links */
  document.querySelectorAll("[data-copy]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const text = btn.getAttribute("data-copy") || "";
      const original = btn.textContent;
      try {
        if (navigator.clipboard && window.isSecureContext) {
          await navigator.clipboard.writeText(text);
        } else {
          const ta = document.createElement("textarea");
          ta.value = text;
          ta.style.position = "fixed";
          ta.style.opacity = "0";
          document.body.appendChild(ta);
          ta.select();
          document.execCommand("copy");
          ta.remove();
        }
        btn.textContent = "已复制";
        btn.classList.add("copied");
        window.setTimeout(() => {
          btn.textContent = original;
          btn.classList.remove("copied");
        }, 1800);
      } catch (err) {
        btn.textContent = "复制失败";
        window.setTimeout(() => { btn.textContent = original; }, 1800);
      }
    });
  });

  /* lightbox for figures marked data-lightbox */
  const figures = Array.from(document.querySelectorAll("figure[data-lightbox] img"));
  if (figures.length) {
    const box = document.createElement("div");
    box.className = "lightbox";
    box.setAttribute("role", "dialog");
    box.setAttribute("aria-modal", "true");
    box.setAttribute("aria-label", "图片预览");
    box.innerHTML = '<button class="lightbox-close" type="button" aria-label="关闭预览">×</button><img alt="">';
    document.body.appendChild(box);
    const imgEl = box.querySelector("img");
    const closeBtn = box.querySelector(".lightbox-close");
    let lastFocus = null;

    const close = () => {
      box.classList.remove("open");
      document.body.style.overflow = "";
      if (lastFocus) lastFocus.focus();
    };
    const open = (img) => {
      lastFocus = document.activeElement;
      imgEl.src = img.currentSrc || img.src;
      imgEl.alt = img.alt || "";
      box.classList.add("open");
      document.body.style.overflow = "hidden";
      closeBtn.focus();
    };

    figures.forEach((img) => {
      img.style.cursor = "zoom-in";
      img.title = "点击放大查看";
      img.addEventListener("click", () => open(img));
    });
    closeBtn.addEventListener("click", close);
    box.addEventListener("click", (e) => { if (e.target === box) close(); });
    document.addEventListener("keydown", (e) => {
      if (e.key === "Escape" && box.classList.contains("open")) close();
    });
  }
})();
