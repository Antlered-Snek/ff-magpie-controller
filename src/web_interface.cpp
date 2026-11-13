#include "web_interface.h"

#include <cmath>
#include <cstdlib>




WebServer server(80);


const char PAGE[] PROGMEM =
	R"HTML(<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1"><title>Magpie Tuning</title><style>
*{box-sizing:border-box}body{margin:0;padding:14px;background:#101923;color:#edf4f7;font:16px system-ui;max-width:680px;margin:auto}h1{font-size:1.4rem}nav{display:grid;grid-template-columns:repeat(4,1fr);gap:5px}button,input{font:inherit}button{padding:10px 4px;border:0;border-radius:8px;background:#304451;color:white}button.sel,form button{background:#55d6be;color:#09241f;font-weight:700}section,aside{margin-top:12px;padding:14px;background:#192632;border-radius:12px}section[hidden]{display:none}label{display:block;margin:10px 0;color:#b8cbd3}input{display:block;width:100%;padding:10px;margin-top:5px;background:#101923;color:white;border:1px solid #49606c;border-radius:7px}form button{width:100%;padding:12px}#pid-form{display:grid;gap:8px}.pid-mode{display:grid;grid-template-columns:1fr 1fr;gap:5px}.pid-mode button{width:100%;padding:12px 8px}.cross-coupling{margin-top:18px;padding-top:14px;border-top:1px solid #304451}.cross-coupling h2{font-size:1.1rem;margin:0}.cross-coupling p{margin:6px 0 12px;color:#b8cbd3;font-size:.9rem}.cross-coupling form{display:grid;gap:8px}#gyro-calibrate{width:100%;margin-top:12px;padding:12px}#gyro-calibration-status{min-height:1.5em;margin-bottom:0}aside{position:sticky;top:0;display:grid;grid-template-columns:1fr 1fr;gap:6px;z-index:1}aside b{font-variant-numeric:tabular-nums}.run{padding:8px;margin-top:10px;background:linear-gradient(90deg,#55d6be,#55d6be) no-repeat;background-size:0 100%;color:#09241f;border-radius:7px;transition:background-size linear}#msg{min-height:1em;color:#ff9a91}#toggle{width:100%;margin-top:10px;padding:12px;font-weight:700;background:#8b3434}#toggle.on{background:#267c54}.direction{display:flex;align-items:center;justify-content:space-between;gap:10px}.direction input[type=checkbox]{appearance:none;display:inline-block;width:48px;height:26px;margin:0;padding:0;border:0;border-radius:99px;background:#52636d;position:relative;cursor:pointer}.direction input[type=checkbox]:after{content:"";position:absolute;top:3px;left:3px;width:20px;height:20px;border-radius:50%;background:white;transition:transform .15s}.direction input[type=checkbox]:checked{background:#267c54}.direction input[type=checkbox]:checked:after{transform:translateX(22px)}
</style><h1>Magpie Tuning</h1><button id="toggle" aria-pressed="false">Grabber: OFF</button><nav><button class="sel" data-v="lin">Linear</button><button data-v="ang">Angular</button><button data-v="pwm">PWM</button><button data-v="pid">Tuning</button></nav>
<aside><strong>Telemetry</strong><span>Linear velocity (m/s) <b id="telemetry-lv">0.00</b></span><span>Angular velocity (deg/s) <b id="telemetry-av">0.00</b></span><span>Grabber state <b id="telemetry-grabber">OFF</b></span><span>Battery voltage <b id="battery">0.00 V</b></span><span>Cell 1 <b id="cell1">0.00 V</b></span><span>Cell 2 <b id="cell2">0.00 V</b></span></aside>
<section id="lin"><form action="/api/velocity/linear"><label>Linear velocity (m/s)<input name="value" type="number" step="any" required></label><label>Duration (ms)<input name="duration_ms" type="number" min="1" max="600000" required></label><button>Send linear command</button><div class="run" hidden></div></form></section>
<section id="ang" hidden><form action="/api/velocity/angular"><label>Angular velocity (deg/s)<input name="value" type="number" step="any" required></label><label>Duration (ms)<input name="duration_ms" type="number" min="1" max="600000" required></label><button>Send angular command</button><div class="run" hidden></div></form></section>
<section id="pwm" hidden><form action="/api/pwm"><label>Shared PWM speed (0-1023)<input name="pwm" type="number" min="0" max="1023" required></label><label class="direction"><span>Left direction: <b>Forward</b></span><input type="checkbox" checked><input name="left_direction" type="hidden" value="1"></label><label class="direction"><span>Right direction: <b>Forward</b></span><input type="checkbox" checked><input name="right_direction" type="hidden" value="1"></label><label>Duration (ms)<input name="duration_ms" type="number" min="1" max="600000" required></label><button>Send PWM command</button><div class="run" hidden></div></form></section>
<section id="pid" hidden><div class="pid-mode"><button type="button" class="sel" data-mode="linear">Linear PID</button><button type="button" data-mode="angular">Angular PID</button></div><form id="pid-form" action="/api/tuning"><input type="hidden" name="mode" value="linear"><label><span id="kp-label">Linear Kp</span><input name="kp" type="number" step="any" required></label><label><span id="ki-label">Linear Ki</span><input name="ki" type="number" step="any" required></label><label><span id="kd-label">Linear Kd</span><input name="kd" type="number" step="any" required></label><button>Update selected PID constants</button><button type="button" id="save-pid">Save selected PID constants</button></form><div class="cross-coupling"><h2>Gyro straight-line correction</h2><p>Gain K adjusts left/right PWM from measured yaw rate during linear motion (PWM per rad/s).</p><form id="cross-coupling-form" action="/api/tuning/cross-coupling"><label>Gyro correction gain K<input name="gain" type="number" min="-100" max="100" step="any" required></label><button>Update gain</button><button type="button" id="save-cross-coupling">Save gain</button></form></div><button id="gyro-calibrate" type="button" class="sel">Start gyrometer calibration</button><p id="gyro-calibration-status" role="status"></p></section><p id="msg" role="status"></p><small>Update values to apply them now; save after tuning results are satisfactory.</small>
<script>
const buttons=[...document.querySelectorAll('nav button')],msg=document.querySelector('#msg');
const gyroCalibrationButton=document.querySelector('#gyro-calibrate'),gyroCalibrationStatus=document.querySelector('#gyro-calibration-status');let gyroCalibrationActive=false;
buttons.forEach(b=>b.onclick=()=>{buttons.forEach(x=>x.classList.toggle('sel',x===b));document.querySelectorAll('section').forEach(x=>x.hidden=x.id!==b.dataset.v)});
const pidForm=document.querySelector('#pid-form'),pidModes=[...document.querySelectorAll('.pid-mode button')],pidValues={linear:['','',''],angular:['','','']};
pidForm.elements.kp.oninput=()=>pidValues[pidForm.elements.mode.value][0]=pidForm.elements.kp.value;
pidForm.elements.ki.oninput=()=>pidValues[pidForm.elements.mode.value][1]=pidForm.elements.ki.value;
pidForm.elements.kd.oninput=()=>pidValues[pidForm.elements.mode.value][2]=pidForm.elements.kd.value;
pidModes.forEach(b=>b.onclick=()=>{let previousMode=pidForm.elements.mode.value;pidValues[previousMode]=[pidForm.elements.kp.value,pidForm.elements.ki.value,pidForm.elements.kd.value];pidModes.forEach(x=>x.classList.toggle('sel',x===b));pidForm.elements.mode.value=b.dataset.mode;pidForm.elements.kp.value=pidValues[b.dataset.mode][0];pidForm.elements.ki.value=pidValues[b.dataset.mode][1];pidForm.elements.kd.value=pidValues[b.dataset.mode][2];document.querySelector('#kp-label').textContent=`${b.dataset.mode==='linear'?'Linear':'Angular'} Kp`;document.querySelector('#ki-label').textContent=`${b.dataset.mode==='linear'?'Linear':'Angular'} Ki`;document.querySelector('#kd-label').textContent=`${b.dataset.mode==='linear'?'Linear':'Angular'} Kd`});
const crossCouplingForm=document.querySelector('#cross-coupling-form');
async function loadPidValues(){try{let r=await fetch('/api/tuning/status');if(!r.ok)throw Error('Tuning status request failed');let s=await r.json();pidValues.linear=[String(s.linear.kp),String(s.linear.ki),String(s.linear.kd)];pidValues.angular=[String(s.angular.kp),String(s.angular.ki),String(s.angular.kd)];pidForm.elements.kp.value=pidValues.linear[0];pidForm.elements.ki.value=pidValues.linear[1];pidForm.elements.kd.value=pidValues.linear[2];crossCouplingForm.elements.gain.value=String(s.cross_coupling_gain)}catch(e){msg.textContent='Could not load current tuning values'}}
loadPidValues();
gyroCalibrationButton.onclick=async()=>{if(gyroCalibrationActive)return;gyroCalibrationActive=true;gyroCalibrationButton.disabled=true;gyroCalibrationButton.textContent='Calibrating...';gyroCalibrationStatus.textContent='Gyrometer calibration running...';await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));try{let r=await fetch('/api/tuning/gyro',{method:'POST'}),j=await r.json();if(!r.ok)throw Error(j.error||'Gyrometer calibration failed');gyroCalibrationStatus.textContent=j.message}catch(e){gyroCalibrationStatus.textContent=e.message||'Connection failed'}finally{gyroCalibrationActive=false;gyroCalibrationButton.disabled=false;gyroCalibrationButton.textContent='Start gyrometer calibration'}};
document.querySelectorAll('.direction input[type=checkbox]').forEach(s=>{const updateDirection=()=>{s.previousElementSibling.querySelector('b').textContent=s.checked?'Forward':'Backward';s.nextElementSibling.value=s.checked?'1':'-1'};s.onchange=updateDirection;updateDirection()});
let activeForm=null;
function run(form,ms){if(activeForm&&activeForm!==form){clearTimeout(activeForm.timer);activeForm.querySelector('.run').textContent='Replaced by another command';delete activeForm.dataset.running}let box=form.querySelector('.run');clearTimeout(form.timer);activeForm=form;form.dataset.running=1;box.hidden=false;box.textContent=`Accepted - timer active for ${Math.ceil(ms/1000)}s`;box.style.transition='none';box.style.backgroundSize='0 100%';box.offsetWidth;box.style.transition=`background-size ${ms}ms linear`;box.style.backgroundSize='100% 100%';form.timer=setTimeout(()=>{box.textContent='Duration complete';delete form.dataset.running;if(activeForm===form)activeForm=null},ms)}
function stopRun(){if(!activeForm)return;clearTimeout(activeForm.timer);activeForm.querySelector('.run').textContent='Command no longer active';delete activeForm.dataset.running;activeForm=null}
document.querySelectorAll('form').forEach(f=>f.onsubmit=async e=>{e.preventDefault();if(!f.reportValidity())return;let b=f.querySelector('button'),old=b.textContent;b.disabled=true;b.textContent='Sending...';msg.textContent='';try{let r=await fetch(f.action,{method:'POST',body:new URLSearchParams(new FormData(f))}),j=await r.json();if(!r.ok)throw Error(j.error);msg.textContent=j.message;if(j.remaining_ms)run(f,j.remaining_ms);else{b.textContent='Stored!';setTimeout(()=>b.textContent=old,900)}}catch(err){msg.textContent=err.message||'Connection failed'}finally{b.disabled=false;if(b.textContent==='Sending...')b.textContent=old}});
const savePid=document.querySelector('#save-pid');
savePid.onclick=async()=>{if(!pidForm.reportValidity())return;savePid.disabled=true;let old=savePid.textContent;savePid.textContent='Saving...';msg.textContent='';try{let r=await fetch('/api/tuning/save',{method:'POST',body:new URLSearchParams(new FormData(pidForm))}),j=await r.json();if(!r.ok)throw Error(j.error);msg.textContent=j.message;savePid.textContent='Saved!';setTimeout(()=>savePid.textContent=old,1200)}catch(e){msg.textContent=e.message||'Connection failed'}finally{savePid.disabled=false;if(savePid.textContent==='Saving...')savePid.textContent=old}};
const saveCrossCoupling=document.querySelector('#save-cross-coupling');
saveCrossCoupling.onclick=async()=>{if(!crossCouplingForm.reportValidity())return;saveCrossCoupling.disabled=true;let old=saveCrossCoupling.textContent;saveCrossCoupling.textContent='Saving...';msg.textContent='';try{let r=await fetch('/api/tuning/cross-coupling/save',{method:'POST',body:new URLSearchParams(new FormData(crossCouplingForm))}),j=await r.json();if(!r.ok)throw Error(j.error);msg.textContent=j.message;saveCrossCoupling.textContent='Saved!';setTimeout(()=>saveCrossCoupling.textContent=old,1200)}catch(e){msg.textContent=e.message||'Connection failed'}finally{saveCrossCoupling.disabled=false;if(saveCrossCoupling.textContent==='Saving...')saveCrossCoupling.textContent=old}};
const toggle=document.querySelector('#toggle');function showState(on){toggle.textContent=`Grabber: ${on?'ON':'OFF'}`;toggle.classList.toggle('on',on);toggle.setAttribute('aria-pressed',on)}
toggle.onclick=async()=>{toggle.disabled=true;try{let r=await fetch('/api/grabber',{method:'POST'}),s=await r.json();if(!r.ok)throw Error(s.error);showState(s.grabber_state)}catch(e){msg.textContent=e.message||'Connection failed'}finally{toggle.disabled=false}};
async function status(){try{let r=await fetch('/api/status');if(!r.ok)throw Error('Status request failed');let s=await r.json();document.querySelector('#telemetry-lv').textContent=s.linear_velocity.toFixed(2);document.querySelector('#telemetry-av').textContent=s.angular_velocity.toFixed(2);document.querySelector('#telemetry-grabber').textContent=s.grabber_state?'ON':'OFF';document.querySelector('#battery').textContent=s.battery_voltage.toFixed(2)+' V';document.querySelector('#cell1').textContent=s.cell1.toFixed(2)+' V';document.querySelector('#cell2').textContent=s.cell2.toFixed(2)+' V'}catch(e){msg.textContent='ESP32 connection lost'}}
status();setInterval(status,500);
</script>)HTML";

bool parseDoubleValue(const char *input, double &value) {
	char *end;
	value = strtod(input, &end);
	return end != input && *end == '\0' && std::isfinite(value);
}

bool readDouble(const char *key, double &value) {
	return server.hasArg(key) &&
		   parseDoubleValue(server.arg(key).c_str(), value);
}

bool readUnsigned(const char *key, uint32_t maxValue, uint32_t &value) {
	if (!server.hasArg(key)) { return false; }
	String input = server.arg(key);
	if (input.isEmpty() || input[0] == '-') { return false; }
	char *end;
	unsigned long parsed = strtoul(input.c_str(), &end, 10);
	if (end == input.c_str() || *end || parsed > maxValue) { return false; }
	value = parsed;
	return true;
}

bool readPidUpdate(PID_Constants &constants, PID_Update &update) {
	if (!server.hasArg("mode") || !server.hasArg("kp") ||
		!server.hasArg("ki")) {
		return false;
	}
	String mode = server.arg("mode");
	const bool failed_to_read_pid = !readDouble("kp", update.kp) || !readDouble("ki", update.ki) || !readDouble("kd", update.kd) ;
	if (failed_to_read_pid) { return false; }
	if (mode == "linear") {
		update.target = PID_ControlTarget::Linear;
		constants.linear.kp = update.kp;
		constants.linear.ki = update.ki;
		constants.linear.kd = update.kd;
		return true;
	}
	if (mode == "angular") {
		update.target = PID_ControlTarget::Angular;
		constants.angular.kp = update.kp;
		constants.angular.ki = update.ki;
		constants.angular.kd = update.kd;
		return true;
	}
	return false;
}

uint32_t remaining(uint32_t started, uint32_t duration) {
	uint32_t elapsed = millis() - started;
	return elapsed >= duration ? 0 : duration - elapsed;
}

void sendError(const char *text) {
	server.send(400, "application/json", String("{\"error\":\"") + text + "\"}");
}











// Actions
void action_velocity(bool is_linear) {
	double value;
	uint32_t duration;
	if (!server.hasArg("value") || !readDouble("value", value) ||
		!readUnsigned("duration_ms", MAX_DURATION_MS, duration) ||
		duration == 0) {
		sendError("Enter a finite velocity and duration (1-600000 ms).");
		return;
	}
	if (is_linear) {
		pilot_state.move.linear = value;
		pilot_state.move.angular = 0.0;
		pilot_state.timedCommand = TimedCommandType::LinearVelocity;
	} else {
		pilot_state.move.linear = 0.0;
		pilot_state.move.angular = value*DEG_TO_RAD;
		pilot_state.timedCommand = TimedCommandType::AngularVelocity;
	}
	pilot_state.timer.started = millis();
	pilot_state.timer.duration = duration;

	// Send to Queue and Message
	BaseType_t queueResult = xQueueOverwrite(desired_twist, &pilot_state.move);
	// Debug only: report accepted web velocity and queue result.
	Serial.printf(
		"DEBUG Web velocity: linear=%.3f angular=%.3f target_twist=%s\n",
		static_cast<double>(pilot_state.move.linear),
		static_cast<double>(pilot_state.move.angular),
		queueResult == pdPASS ? "OK" : "FAILED");
	server.send(200, "application/json",
				String("{\"message\":\"Velocity accepted; timer started.\",\"remaining_ms\":") +
					duration + "}");
}

void action_pwm() {
	uint32_t pwm, duration;
	int8_t leftDirection, rightDirection;
	const String leftDirectionArg = server.arg("left_direction");
	const String rightDirectionArg = server.arg("right_direction");
	if (!readUnsigned("pwm", 1023, pwm) ||
		(leftDirectionArg != "1" && leftDirectionArg != "-1") ||
		(rightDirectionArg != "1" && rightDirectionArg != "-1") ||
		!readUnsigned("duration_ms", MAX_DURATION_MS, duration) ||
		duration == 0) {
		sendError("PWM must be 0-1023, directions -1/1, and duration 1-600000 ms.");
		return;
	}
	leftDirection = static_cast<int8_t>(leftDirectionArg.toInt());
	rightDirection = static_cast<int8_t>(rightDirectionArg.toInt());
	pilot_state.move.linear = 0.0;
	pilot_state.move.angular = 0.0;
	xQueueOverwrite(desired_twist, &pilot_state.move);
	pilot_state.drive.direction.left = leftDirection;
	pilot_state.drive.direction.right = rightDirection;
	pilot_state.timer.started = millis();
	pilot_state.timer.duration = duration;
	pilot_state.timedCommand = TimedCommandType::Pwm;

	// Process to safe PWM
	pilot_state.drive.pwm = static_cast<uint16_t>(pwm);

	// Send to Queue and Message
	BaseType_t queueResult = xQueueOverwrite(pwm_request, &pilot_state.drive);
	if (queueResult != pdPASS) {
		pilot_state.timer.duration = 0;
		pilot_state.timedCommand = TimedCommandType::None;
		server.send(500, "application/json",
					"{\"error\":\"PWM request could not be sent to the controller.\"}");
		return;
	}
	
	// Debug only: report accepted web PWM values and queue result.
	Serial.printf(
		"DEBUG Web PWM: shared=%u left_dir=%d right_dir=%d pwm_request=%s\n",
		static_cast<unsigned>(pilot_state.drive.pwm),
		static_cast<int>(pilot_state.drive.direction.left),
		static_cast<int>(pilot_state.drive.direction.right),
		queueResult == pdPASS ? "OK" : "FAILED");
	server.send(200, "application/json",
				String("{\"message\":\"PWM accepted; timer started.\",\"remaining_ms\":") +
					duration + "}");
}

void action_tuning(bool save) {
	PID_Constants constants = pilot_state.pid_constants;
	PID_Update update{};
	if (!readPidUpdate(constants, update)) {
		sendError("Choose linear or angular and enter finite Kp/Ki/Kd constants.");
		return;
	}
	pilot_state.pid_constants = constants;

	if (save) {	store_pid_constants(update.kp, update.ki, update.kd, update.target); }
	BaseType_t queueResult = xQueueOverwrite(pid_update, &update);
	const char *target = (update.target == PID_ControlTarget::Linear) ? "linear" : "angular";
	Serial.printf(save ? "DEBUG Saved %s PID: kp=%.5g ki=%.5g kd=%.5g queue=%s\n"
					   : "DEBUG Web %s PID: kp=%.5g ki=%.5g kd=%.5g queue=%s\n",
				 target, update.kp, update.ki, update.kd,
				 queueResult == pdPASS ? "OK" : "FAILED");
	if (queueResult != pdPASS) {
		server.send(500, "application/json",
					save
						? "{\"error\":\"PID constants were saved, but the live queue update failed.\"}"
						: "{\"error\":\"PID values were updated locally, but the queue update failed.\"}");
		return;
	}
	server.send(200, "application/json",
				update.target == PID_ControlTarget::Linear
					? (save
						? "{\"message\":\"Linear PID constants saved to Preferences.\"}"
						: "{\"message\":\"Linear PID constants updated.\"}")
					: (save
						? "{\"message\":\"Angular PID constants saved to Preferences.\"}"
						: "{\"message\":\"Angular PID constants updated.\"}"));
}

void action_cross_coupling(bool save) {
	double gain;
	const bool invalid_gain = !readDouble("gain", gain) || gain < -100.0 || gain > 100.0;
	if (invalid_gain) {
		sendError("Enter a finite cross-coupling gain from -100 to 100.");
		return;
	}

	Cross_Coupling_Update received;
	received.gain = gain;
	if (xQueueOverwrite(cross_coupling, &received) != pdPASS) {
		server.send(500, "application/json",
					"{\"error\":\"Cross-coupling gain could not be sent to the controller.\"}");
		return;
	}
	pilot_state.cross_couple_constant = received;

	if (save) { store_cross_couple_constant(gain); }
	server.send(200, "application/json",
				save
					? "{\"message\":\"Cross-coupling gain updated and saved to Preferences.\"}"
					: "{\"message\":\"Cross-coupling gain updated for this session.\"}");
}

void action_gyro_calibration() {
	calibrate_gyro_z();
	server.send(200, "application/json",
				"{\"message\":\"Gyrometer calibration complete.\"}");
}

void action_pid_status() {
	char json[384];
	snprintf(json, sizeof(json),
			 "{\"linear\":{\"kp\":%.17g,\"ki\":%.17g,\"kd\":%.17g},"
			 "\"angular\":{\"kp\":%.17g,\"ki\":%.17g,\"kd\":%.17g},"
			 "\"cross_coupling_gain\":%.17g}",
			 pilot_state.pid_constants.linear.kp,
			 pilot_state.pid_constants.linear.ki,
			 pilot_state.pid_constants.linear.kd,
			 pilot_state.pid_constants.angular.kp,
			 pilot_state.pid_constants.angular.ki,
			 pilot_state.pid_constants.angular.kd,
			 pilot_state.cross_couple_constant);
	server.send(200, "application/json", json);
}

void action_grabber() {
	pilot_state.grabber.state = !pilot_state.grabber.state;

	// Send to Queue and Message
	BaseType_t queueResult = xQueueOverwrite(grab, &pilot_state.grabber);
	// Debug only: report accepted web grabber state and queue result.
	Serial.printf(
		"DEBUG Web grabber: state=%s grab=%s\n",
		pilot_state.grabber.state ? "ON" : "OFF",
		queueResult == pdPASS ? "OK" : "FAILED");
	server.send(200, "application/json",
				pilot_state.grabber.state ? "{\"grabber_state\":true}"
										  : "{\"grabber_state\":false}");
}

void action_telemetry() {
	float cell1Voltage = pilot_state.telemetry.battery.cell1_mv / 1000.0f;
	float cell2Voltage = pilot_state.telemetry.battery.cell2_mv / 1000.0f;
	float batteryVoltage = cell1Voltage + cell2Voltage;

	// Send JSON
	char json[192];
	snprintf(json, sizeof(json),
			 "{\"linear_velocity\":%.7g,\"angular_velocity\":%.7g,"
			 "\"grabber_state\":%s,\"battery_voltage\":%.2f,"
			 "\"cell1\":%.2f,\"cell2\":%.2f}",
			 static_cast<double>(pilot_state.telemetry.move.linear),
			 static_cast<double>(pilot_state.telemetry.move.angular*RAD_TO_DEG),
			 pilot_state.telemetry.grabber.state ? "true" : "false",
			 static_cast<double>(batteryVoltage),
			 static_cast<double>(cell1Voltage),
			 static_cast<double>(cell2Voltage));
	server.send(200, "application/json", json);
}










// handling
void beginWebInterface() {
	server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
	server.on("/api/status", 			HTTP_GET , [] { action_telemetry(); });
	server.on("/api/velocity/linear",	HTTP_POST, [] { action_velocity(true); });
	server.on("/api/velocity/angular",	HTTP_POST, [] { action_velocity(false); });
	server.on("/api/pwm",				HTTP_POST, [] { action_pwm(); });
	server.on("/api/tuning",			HTTP_POST, [] { action_tuning(false); });
	server.on("/api/tuning/save",		HTTP_POST, [] { action_tuning(true); });
	server.on("/api/tuning/status",		HTTP_GET, [] { action_pid_status(); });
	server.on("/api/tuning/cross-coupling", HTTP_POST, [] { action_cross_coupling(false); });
	server.on("/api/tuning/cross-coupling/save", HTTP_POST, [] { action_cross_coupling(true); });
	server.on("/api/tuning/gyro",		HTTP_POST, [] { action_gyro_calibration(); });
	server.on("/api/grabber",			HTTP_POST, [] { action_grabber(); });
	server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
	server.begin();
}

void handleWebInterface() { server.handleClient(); }
