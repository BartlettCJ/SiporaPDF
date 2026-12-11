"use strict";

const search = document.getElementById("command-search");
const input = document.getElementById("command-filter");
const status = document.getElementById("command-search-status");
const rows = [...document.querySelectorAll(".commands tbody tr")];

input.addEventListener("input", () => {
    const words = input.value.toLowerCase().trim().split(/\s+/);
    let matches = 0;
    for (const row of rows) {
        const text = row.textContent.toLowerCase();
        row.hidden = !words.every(word => text.includes(word));
        matches += Number(!row.hidden);
    }
    status.textContent = `${matches} of ${rows.length} commands`;
});

search.hidden = false;
