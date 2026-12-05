// [rc4l] A look at the surface under the crosshair, and what the level mesh holds for it.
import { exec } from "./capture.mjs";
import { moveTo } from "./shot.mjs";

// [rc4l] What is the surface under the crosshair, and what does the mesh hold for it?
//
// The loop this replaces: screenshot, guess a cause, rebuild, ask someone to walk back there and
// look again. Four rounds of that on one pane of glass. The question every round was really asking
// is "what does the mesh say about THIS surface", and it is one command against a running instance.
// [rc4l] Stood there by moveTo, which resumes the sim first, since a paused one never updates the eye height and the ray started at the feet.
export async function look(c, at = null, command = "fua_look") {
  if (at) await moveTo(c, at);
  return exec(c, command);
}
