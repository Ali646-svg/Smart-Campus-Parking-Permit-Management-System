"use strict";
document.querySelectorAll(".demo-account").forEach(button => {
  button.addEventListener("click", () => {
    document.querySelector('[name=email]').value = button.dataset.email;
    document.querySelector('[name=password]').value = "Campus123!";
  });
});
document.querySelectorAll(".photo-form").forEach(form => {
  form.addEventListener("submit", event => {
    event.preventDefault();
    const file = form.querySelector("[data-photo]").files[0];
    if (!file || file.size > 1048576 || !["image/png","image/jpeg"].includes(file.type)) {
      alert("Select a PNG or JPEG photo no larger than 1 MB."); return;
    }
    const reader = new FileReader();
    reader.onload = () => {
      form.querySelector('[name=photo]').value = reader.result;
      form.submit();
    };
    reader.readAsDataURL(file);
  });
});
if (document.querySelector("[data-zone]")) {
  const update = async () => {
    try {
      const response = await fetch("/api/zones", {cache:"no-store"});
      if (!response.ok) return;
      const zones = await response.json();
      zones.forEach(zone => {
        const card = document.querySelector('[data-zone="'+zone.zone+'"]');
        if (!card) return;
        for (const field of ["free","occupied","total","reserved"]) {
          card.querySelector('[data-field="'+field+'"]').textContent = zone[field];
        }
        card.querySelector(".zone-status").textContent = zone.status;
        card.querySelector(".zone-status").className = "zone-status status "+zone.status.toLowerCase();
        card.querySelector("progress").max = zone.total;
        card.querySelector("progress").value = zone.occupied;
        card.querySelector('[data-field="nearest"]').textContent = zone.nearest ? "Nearest open zone: "+zone.nearest+" (eligibility still applies)" : "";
      });
    } catch (_) { /* retry with next poll */ }
  };
  setInterval(update, 1000);
}
