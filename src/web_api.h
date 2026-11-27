#pragma once

// HTTP REST API + web UI (Phase 7). Runs in loop(), so handlers can use the
// IR and storage modules without locking.
//
//   GET    /                         web UI (remote)
//   GET    /learn                    web UI (learn AC power: 5 ON + 5 OFF)
//   GET    /style.css                shared stylesheet
//   GET    /api/status               device info
//   GET    /api/captures[?since=id]  recent IR captures newer than id
//   GET    /api/codes                list saved codes
//   GET    /api/code?name=x          one code, full JSON (incl. raw timings)
//   POST   /api/codes                add/replace a code (JSON body)
//   DELETE /api/codes?name=x         delete a code
//   POST   /api/send?name=x          transmit a saved code
//   POST   /api/learn?name=x[&sec=n] start learn mode
//   GET    /api/learn                learn status
//   POST   /api/learn/cancel         cancel learn mode
namespace web_api {

void begin();
void loop();

}  // namespace web_api
