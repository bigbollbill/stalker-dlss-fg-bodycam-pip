const byId = (id) => document.getElementById(id);
const steps = byId("steps");
let trace = [];
let index = 0;

function select(position) {
  if (position < 0 || position >= trace.length) return;
  index = position;
  const step = trace[index];
  for (const key of ["layer", "title", "detail", "before", "after"]) {
    byId(key).textContent = step[key];
  }
  const buttons = steps.querySelectorAll("button");
  buttons.forEach((button, i) => {
    if (i === index) button.setAttribute("aria-current", "step");
    else button.removeAttribute("aria-current");
  });
  const link = byId("source-link");
  link.hidden = Boolean(step.error);
  link.href = `/source/${step.id}${location.search}#L${step.line}`;
  byId("file").textContent = step.file + (step.line ? ":" + step.line : "");
  byId("excerpt").textContent = step.error || step.excerpt;
  byId("prev").disabled = index === 0;
  byId("next").disabled = index === trace.length - 1;
  history.replaceState(null, "", "#" + step.id);
}

async function load() {
  const response = await fetch("/trace" + location.search);
  if (!response.ok) throw new Error("Could not read the trace");
  const data = await response.json();
  trace = data.steps;
  byId("trace-title").textContent = data.title;
  byId("trace-description").textContent = data.description;
  const choices = Object.entries(data.menu);
  if (choices.length > 1) {
    const picker = byId("trace-select");
    for (const [id, title] of choices) picker.add(new Option(title, id));
    picker.value = data.id;
    picker.addEventListener("change", () => {
      location.assign("/?trace=" + encodeURIComponent(picker.value));
    });
    byId("trace-picker").hidden = false;
  }
  for (const [i, step] of trace.entries()) {
    const item = document.createElement("li");
    const button = document.createElement("button");
    button.type = "button";
    const label = document.createElement("span");
    label.textContent = step.title;
    const layer = document.createElement("small");
    layer.textContent = step.layer;
    button.append(label, layer);
    button.addEventListener("click", () => select(i));
    item.append(button);
    steps.append(item);
  }
  const initial = trace.findIndex((step) => "#" + step.id === location.hash);
  select(Math.max(initial, 0));
}

byId("prev").addEventListener("click", () => select(index - 1));
byId("next").addEventListener("click", () => select(index + 1));
load().catch((error) => { byId("title").textContent = error.message; });
