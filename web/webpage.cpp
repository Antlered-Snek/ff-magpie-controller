#include "web_interface.h"

const char PAGE[] PROGMEM =
R"HTML(


<!doctype html>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Magpie Tuning</title>
<style>
:root {
	--color-page-background: #101923;
	--color-page-text: #edf4f7;
	--color-button-background: #304451;
	--color-button-text: white;
	--color-accent: #55d6be;
	--color-accent-text: #09241f;
	--color-panel-background: #192632;
	--color-label-text: #b8cbd3;
	--color-input-border: #49606c;
	--color-error-text: #ff9a91;
	--color-toggle-background: #8b3434;
	--color-success: #267c54;
	--color-switch-background: #52636d;
}
* {
	box-sizing: border-box;
}
body {
	margin: 0;
	padding: 14px;
	background: var(--color-page-background);
	color: var(--color-page-text);
	font: 16px system-ui;
	max-width: 1200px;
	margin: auto;
}
h1 {
	font-size: 1.4rem;
}
nav {
	display: grid;
	grid-template-columns: repeat(3, 1fr);
	gap: 5px;
}
button,
input,
select {
	font: inherit;
}
button {
	padding: 10px 4px;
	border: 0;
	border-radius: 8px;
	background: var(--color-button-background);
	color: var(--color-button-text);
}
button.sel,
form button {
	background: var(--color-accent);
	color: var(--color-accent-text);
	font-weight: 700;
}
section,
aside {
	margin-top: 12px;
	padding: 14px;
	background: var(--color-panel-background);
	border-radius: 12px;
}
section[hidden] {
	display: none;
}
label {
	display: block;
	margin: 10px 0;
	color: var(--color-label-text);
}
#feedforward-field[hidden] {
	display: none;
}
input {
	display: block;
	width: 100%;
	padding: 10px;
	margin-top: 5px;
	background: var(--color-page-background);
	color: var(--color-button-text);
	border: 1px solid var(--color-input-border);
	border-radius: 7px;
}
#dsp-target {
	display: block;
	width: 100%;
	padding: 10px;
	margin-top: 5px;
	background: var(--color-page-background);
	color: var(--color-button-text);
	border: 1px solid var(--color-input-border);
	border-radius: 7px;
}
form button {
	width: 100%;
	padding: 12px;
}
#pid-form {
	display: grid;
	gap: 8px;
}
.pid-mode {
	display: grid;
	grid-template-columns: repeat(3, 1fr);
	gap: 5px;
}
.pid-mode button {
	width: 100%;
	padding: 12px 8px;
}
#gyro-calibrate {
	width: 100%;
	margin-top: 12px;
	padding: 12px;
}
#gyro-calibration-status {
	min-height: 1.5em;
	margin-bottom: 0;
}
#telemetry {
	display: grid;
	grid-template-columns: repeat(3, minmax(0, 1fr));
	gap: 10px;
	margin: 0 0 16px;
}
.telemetry-heading {
	grid-column: 1 / -1;
	display: flex;
	align-items: center;
	justify-content: space-between;
	gap: 12px;
}
.telemetry-heading h2 {
	margin: 0;
	font-size: 1.1rem;
}
.telemetry-connection {
	display: inline-flex;
	align-items: center;
	gap: 7px;
	color: var(--color-label-text);
	font-size: .85rem;
}
.telemetry-connection::before {
	content: "";
	width: 8px;
	height: 8px;
	border-radius: 50%;
	background: var(--color-switch-background);
}
.telemetry-connection.connected::before {
	background: var(--color-accent);
	box-shadow: 0 0 8px var(--color-accent);
}
.telemetry-connection.offline::before {
	background: var(--color-error-text);
}
.telemetry-group {
	min-width: 0;
	padding: 12px;
	background: var(--color-page-background);
	border-radius: 9px;
}
.telemetry-group h3 {
	margin: 0 0 10px;
	color: var(--color-label-text);
	font-size: .75rem;
	letter-spacing: .07em;
	text-transform: uppercase;
}
.telemetry-values {
	display: grid;
	gap: 10px;
}
.telemetry-item {
	display: flex;
	align-items: center;
	justify-content: space-between;
	gap: 8px;
	color: var(--color-label-text);
	font-size: .85rem;
}
.telemetry-value {
	color: var(--color-page-text);
	font-size: 1rem;
	font-variant-numeric: tabular-nums;
	white-space: nowrap;
}
.telemetry-unit {
	color: var(--color-label-text);
	font-size: .75rem;
}
.telemetry-state {
	padding: 3px 9px;
	border-radius: 99px;
	background: var(--color-toggle-background);
	color: var(--color-button-text);
	font-size: .8rem;
}
.telemetry-state.on {
	background: var(--color-success);
}
@media (max-width: 760px) {
	#telemetry {
		grid-template-columns: repeat(2, minmax(0, 1fr));
	}
	.telemetry-group:last-child {
		grid-column: 1 / -1;
	}
}
.run {
	padding: 8px;
	margin-top: 10px;
	background: linear-gradient(90deg, var(--color-accent), var(--color-accent)) no-repeat;
	background-size: 0 100%;
	color: var(--color-accent-text);
	border-radius: 7px;
	transition: background-size linear;
}
#msg {
	min-height: 1em;
	color: var(--color-error-text);
}
#toggle {
	width: 100%;
	margin-top: 10px;
	margin-bottom: 20px;
	padding: 12px;
	font-weight: 700;
	background: var(--color-toggle-background);
}
#toggle.on {
	background: var(--color-success);
}
.layout {
	display: flex;
	align-items: flex-start;
	gap: 12px;
}
#control-stack,
#right-panel {
	flex: 1 1 0;
	min-width: 0;
}
#control-stack,
#right-panel {
	display: grid;
	gap: 12px;
}
#movement-panel,
#tuning-panel,
#servo-panel,
#dsp-panel {
	margin-top: 0;
}
#movement-panel h2,
#tuning-panel h2,
#servo-panel h2,
#dsp-panel h2 {
	margin-top: 0;
}
#movement-panel > section {
	margin: 12px 0 0;
	padding: 0;
	background: none;
}
#servo-panel form,
#dsp-panel form {
	display: grid;
	gap: 8px;
}
#servo-panel button,
#dsp-panel button {
	width: 100%;
	padding: 12px;
}
.fft-controls {
	display: grid;
	gap: 8px;
}
#fft-progress {
	display: block;
	width: 100%;
}
#fft-canvas {
	display: block;
	width: 100%;
	height: 260px;
	margin-top: 12px;
	background: var(--color-page-background);
	border-radius: 8px;
}
#fft-status {
	min-height: 1.5em;
	overflow-wrap: anywhere;
}
.feedforward-grid {
	display: grid;
	grid-template-columns: 1fr 1fr;
	gap: 8px;
}
@media (max-width: 760px) {
	.layout {
		flex-direction: column;
	}
	#control-stack,
	#right-panel {
		width: 100%;
	}
	.feedforward-grid {
		grid-template-columns: 1fr;
	}
}
.direction {
	display: flex;
	align-items: center;
	justify-content: space-between;
	gap: 10px;
}
.direction input[type=checkbox] {
	appearance: none;
	display: inline-block;
	width: 48px;
	height: 26px;
	margin: 0;
	padding: 0;
	border: 0;
	border-radius: 99px;
	background: var(--color-switch-background);
	position: relative;
	cursor: pointer;
}
.direction input[type=checkbox]:after {
	content: "";
	position: absolute;
	top: 3px;
	left: 3px;
	width: 20px;
	height: 20px;
	border-radius: 50%;
	background: var(--color-button-text);
	transition: transform .15s;
}
.direction input[type=checkbox]:checked {
	background: var(--color-success);
}
.direction input[type=checkbox]:checked:after {
	transform: translateX(22px);
}
</style>

<h1>Magpie Tuning</h1>
<button id="toggle" aria-pressed="false">Grabber: OFF</button>
<aside id="telemetry" aria-label="Live telemetry">
	<div class="telemetry-heading">
		<h2>Live telemetry</h2>
		<span id="telemetry-connection" class="telemetry-connection">Connecting</span>
	</div>
	<div class="telemetry-group">
		<h3>Motion</h3>
		<div class="telemetry-values">
			<div class="telemetry-item">Linear velocity <span class="telemetry-value"><b id="telemetry-lv">0.00</b> <span class="telemetry-unit">m/s</span></span></div>
			<div class="telemetry-item">Angular velocity <span class="telemetry-value"><b id="telemetry-av">0.00</b> <span class="telemetry-unit">deg/s</span></span></div>
		</div>
	</div>
	<div class="telemetry-group">
		<h3>Power</h3>
		<div class="telemetry-values">
			<div class="telemetry-item">Battery pack <b id="battery" class="telemetry-value">0.00 V</b></div>
			<div class="telemetry-item">Cell 1 <b id="cell1" class="telemetry-value">0.00 V</b></div>
			<div class="telemetry-item">Cell 2 <b id="cell2" class="telemetry-value">0.00 V</b></div>
		</div>
	</div>
	<div class="telemetry-group">
		<h3>Grabber</h3>
		<div class="telemetry-values">
			<div class="telemetry-item">State <b id="telemetry-grabber" class="telemetry-state">OFF</b></div>
		</div>
	</div>
</aside>
<div class="layout">
<div id="control-stack">
<section id="movement-panel">
<h2>Velocity Control</h2>
<nav>
	<button class="sel" data-v="lin">Linear</button>
	<button data-v="ang">Angular</button>
	<button data-v="pwm">PWM</button>
</nav>

<section id="lin">
	<form action="/api/velocity/linear">
	<label>Linear velocity (m/s)<input name="value" type="number" step="any" required></label>
	<label>Duration (ms)<input name="duration_ms" type="number" min="1" max="600000" required></label>
	<button>Send linear command</button>
	<div class="run" hidden></div>
	</form>
</section>

<section id="ang" hidden>
	<form action="/api/velocity/angular">
	<label>Angular velocity (deg/s)<input name="value" type="number" step="any" required></label>
	<label>Duration (ms)<input name="duration_ms" type="number" min="1" max="600000" required></label>
	<button>Send angular command</button>
	<div class="run" hidden></div>
	</form>
</section>

<section id="pwm" hidden>
	<form action="/api/pwm">
	<label>Shared PWM speed (0-1023)<input name="pwm" type="number" min="0" max="1023" required></label>
	<label class="direction">
		<span>Left direction: <b>Forward</b></span>
		<input type="checkbox" checked>
		<input name="left_direction" type="hidden" value="1">
	</label>
	<label class="direction">
		<span>Right direction: <b>Forward</b></span>
		<input type="checkbox" checked>
		<input name="right_direction" type="hidden" value="1">
	</label>
	<label>Duration (ms)<input name="duration_ms" type="number" min="1" max="600000" required></label>
	<button>Send PWM command</button>
	<div class="run" hidden></div>
	</form>
</section>
</section>

<section id="tuning-panel">
<h2>PID Tuning</h2>
<div id="pid">
	<div class="pid-mode">
	<button type="button" class="sel" data-mode="linear">Linear PID</button>
	<button type="button" data-mode="angular">Angular PID</button>
	<button type="button" data-mode="yaw">Yaw correction PID</button>
	</div>
	<form id="pid-form" action="/api/tuning">
	<input type="hidden" name="mode" value="linear">
	<label><span id="kp-label">Linear Kp</span><input name="kp" type="number" step="any" required></label>
	<label><span id="ki-label">Linear Ki</span><input name="ki" type="number" step="any" required></label>
	<label><span id="kd-label">Linear Kd</span><input name="kd" type="number" step="any" required></label>
	<div id="feedforward-field">
		<span id="feedforward-label">Linear feedforward</span>
		<div class="feedforward-grid">
		<label><span id="kvf-label">Velocity feedforward (Kvf)</span><input name="kvf" type="number" step="any" required></label>
		<label><span id="ksf-label">Static feedforward (Ksf)</span><input name="ksf" type="number" step="any" required></label>
		</div>
	</div>
	<button>Update selected PID constants</button>
	<button type="button" id="save-pid">Save selected PID constants</button>
	</form>
	<p>Yaw correction tracks integrated gyrometer yaw in radians during each linear command and drives it toward zero.</p>
	<button id="gyro-calibrate" type="button" class="sel">Start gyrometer calibration</button>
	<p id="gyro-calibration-status" role="status"></p>
</div>

<p id="msg" role="status"></p>
<small>Update values to apply them now; save after tuning results are satisfactory.</small>
</section>
</div>

<div id="right-panel">
<section id="servo-panel">
	<h2>Servo Positions</h2>
	<form id="servo-form" action="/api/tuning/servo">
		<label>Storage position (microseconds)
			<input name="storage_us" type="number" min="500" max="2500" step="1" required>
		</label>
		<label>Deployment position (microseconds)
			<input name="deployment_us" type="number" min="500" max="2500" step="1" required>
		</label>
		<button type="submit">Update and save servo positions</button>
	</form>
	<p id="servo-status" role="status">Loading saved servo positions...</p>
</section>

<section id="dsp-panel">
	<h2>Lowpass Filter FFT Analysis</h2>
	<form id="cutoff-form" action="/api/tuning/cutoff">
		<label>Sensor
			<select name="target" id="dsp-target">
				<option value="encoder">Encoder</option>
				<option value="gyrometer">Gyrometer</option>
			</select>
		</label>
		<label>Low-pass cutoff frequency (Hz)
			<input name="cutoff_hz" type="number" min="0.01" max="24.99" step="any" required>
		</label>
		<button type="submit">Apply cutoff frequency</button>
	</form>
	<div class="fft-controls">
		<button id="fft-analyze" type="button">Capture samples and analyze FFT</button>
		<button id="fft-download" type="button" disabled>Download FFT data as CSV</button>
	</div>
	<progress id="fft-progress" max="512" value="0" aria-label="Sample capture progress"></progress>
	<p id="fft-status" role="status">Ready to capture 512 samples.</p>
	<canvas id="fft-canvas" aria-label="Sensor frequency spectrum"></canvas>
</section>
</div>
</div>

<script>
const buttons=[...document.querySelectorAll('nav button')];
const msg=document.querySelector('#msg');

buttons.forEach(b=>{
	b.onclick=()=>{
	buttons.forEach(x=>x.classList.toggle('sel',x===b));
	document.querySelectorAll('#movement-panel > section').forEach(x=>x.hidden=x.id!==b.dataset.v)
	}
});

const pidForm=document.querySelector('#pid-form');
const pidModes=[...document.querySelectorAll('.pid-mode button')];
const pidValues={
	linear:['','',''],
	angular:['','',''],
	yaw:['','','']
};
const pidNames={
	linear:'Linear',
	angular:'Angular',
	yaw:'Yaw correction'
};
const feedforwardValues={
	linear:['',''],
	angular:['','']
};
const feedforwardField=document.querySelector('#feedforward-field');

pidForm.elements.kp.oninput=()=>pidValues[pidForm.elements.mode.value][0]=pidForm.elements.kp.value;
pidForm.elements.ki.oninput=()=>pidValues[pidForm.elements.mode.value][1]=pidForm.elements.ki.value;
pidForm.elements.kd.oninput=()=>pidValues[pidForm.elements.mode.value][2]=pidForm.elements.kd.value;
pidForm.elements.kvf.oninput=()=>feedforwardValues[pidForm.elements.mode.value][0]=pidForm.elements.kvf.value;
pidForm.elements.ksf.oninput=()=>feedforwardValues[pidForm.elements.mode.value][1]=pidForm.elements.ksf.value;
pidModes.forEach(b=>b.onclick=()=>{
	let previousMode=pidForm.elements.mode.value;
	pidValues[previousMode]=[pidForm.elements.kp.value,pidForm.elements.ki.value,pidForm.elements.kd.value];
	if(previousMode!=='yaw')feedforwardValues[previousMode]=[pidForm.elements.kvf.value,pidForm.elements.ksf.value];
	pidModes.forEach(x=>x.classList.toggle('sel',x===b));
	pidForm.elements.mode.value=b.dataset.mode;
	pidForm.elements.kp.value=pidValues[b.dataset.mode][0];
	pidForm.elements.ki.value=pidValues[b.dataset.mode][1];
	pidForm.elements.kd.value=pidValues[b.dataset.mode][2];
	const usesFeedforward=b.dataset.mode!=='yaw';
	feedforwardField.hidden=!usesFeedforward;
	pidForm.elements.kvf.required=usesFeedforward;
	pidForm.elements.ksf.required=usesFeedforward;
	if(usesFeedforward){
	pidForm.elements.kvf.value=feedforwardValues[b.dataset.mode][0];
	pidForm.elements.ksf.value=feedforwardValues[b.dataset.mode][1];
	document.querySelector('#feedforward-label').textContent=`${pidNames[b.dataset.mode]} feedforward`
	}
	document.querySelector('#kp-label').textContent=`${pidNames[b.dataset.mode]} Kp`;
	document.querySelector('#ki-label').textContent=`${pidNames[b.dataset.mode]} Ki`;
	document.querySelector('#kd-label').textContent=`${pidNames[b.dataset.mode]} Kd`;
});
async function loadPidValues(){
	try{
	let r=await fetch('/api/tuning/status');
	if(!r.ok)throw Error('Tuning status request failed');
	let s=await r.json();
	pidValues.linear=[String(s.linear.kp),String(s.linear.ki),String(s.linear.kd)];
	pidValues.angular=[String(s.angular.kp),String(s.angular.ki),String(s.angular.kd)];
	pidValues.yaw=[String(s.yaw.kp),String(s.yaw.ki),String(s.yaw.kd)];
	feedforwardValues.linear=[String(s.linear.kvf),String(s.linear.ksf)];
	feedforwardValues.angular=[String(s.angular.kvf),String(s.angular.ksf)];
	const mode=pidForm.elements.mode.value;
	pidForm.elements.kp.value=pidValues[mode][0];
	pidForm.elements.ki.value=pidValues[mode][1];
	pidForm.elements.kd.value=pidValues[mode][2];
	if(mode!=='yaw'){
		pidForm.elements.kvf.value=feedforwardValues[mode][0];
		pidForm.elements.ksf.value=feedforwardValues[mode][1]
	}
	}catch(e){
	msg.textContent='Could not load current tuning values'
	}
}
loadPidValues();

const gyroCalibrationButton=document.querySelector('#gyro-calibrate'),gyroCalibrationStatus=document.querySelector('#gyro-calibration-status');
let gyroCalibrationActive=false;
gyroCalibrationButton.onclick=async()=>{
	if(gyroCalibrationActive)return;
	gyroCalibrationActive=true;
	gyroCalibrationButton.disabled=true;
	gyroCalibrationButton.textContent='Calibrating...';
	gyroCalibrationStatus.textContent='Gyrometer calibration running...';
	await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));
	try{
	let r=await fetch('/api/tuning/gyro',{method:'POST'}),j=await r.json();
	if(!r.ok)throw Error(j.error||'Gyrometer calibration failed');
	gyroCalibrationStatus.textContent=j.message
	}catch(e){
	gyroCalibrationStatus.textContent=e.message||'Connection failed'
	}finally{
	gyroCalibrationActive=false;
	gyroCalibrationButton.disabled=false;
	gyroCalibrationButton.textContent='Start gyrometer calibration'
	}
};

document.querySelectorAll('.direction input[type=checkbox]').forEach(s=>{
	const updateDirection=()=>{
	s.previousElementSibling.querySelector('b').textContent=s.checked?'Forward':'Backward';
	s.nextElementSibling.value=s.checked?'1':'-1'
	};
	s.onchange=updateDirection;
	updateDirection()
});

let activeForm=null;
function run(form,ms){
	if(activeForm&&activeForm!==form){
	clearTimeout(activeForm.timer);
	activeForm.querySelector('.run').textContent='Replaced by another command';
	delete activeForm.dataset.running
	}
	let box=form.querySelector('.run');
	clearTimeout(form.timer);
	activeForm=form;
	form.dataset.running=1;
	box.hidden=false;
	box.textContent=`Accepted - timer active for ${Math.ceil(ms/1000)}s`;
	box.style.transition='none';
	box.style.backgroundSize='0 100%';
	box.offsetWidth;
	box.style.transition=`background-size ${ms}ms linear`;
	box.style.backgroundSize='100% 100%';
	form.timer=setTimeout(()=>{
	box.textContent='Duration complete';
	delete form.dataset.running;
	if(activeForm===form)activeForm=null
	},ms)
}
function stopRun(){
	if(!activeForm)return;
	clearTimeout(activeForm.timer);
	activeForm.querySelector('.run').textContent='Command no longer active';
	delete activeForm.dataset.running;
	activeForm=null
}

document.querySelectorAll('form').forEach(f=>{
	f.onsubmit=async e=>{
	e.preventDefault();
	if(!f.reportValidity())return;
	let b=f.querySelector('button'),old=b.textContent;
	b.disabled=true;
	b.textContent='Sending...';
	msg.textContent='';
	try{
		let r=await fetch(f.action,{method:'POST',body:new URLSearchParams(new FormData(f))}),j=await r.json();
		if(!r.ok)throw Error(j.error);
		msg.textContent=j.message;
		if(f.id==='cutoff-form'){
			estimatedCutoffHz=Number(f.elements.cutoff_hz.value);
			drawSpectrum(lastSpectrum)
		}
		if(j.remaining_ms)run(f,j.remaining_ms);
		else{
		b.textContent='Stored!';
		setTimeout(()=>b.textContent=old,900)
		}
	}catch(err){
		msg.textContent=err.message||'Connection failed'
	}finally{
		b.disabled=false;
		if(b.textContent==='Sending...')b.textContent=old
	}
	}
});

const servoForm=document.querySelector('#servo-form');
const servoStatus=document.querySelector('#servo-status');
async function loadServoPositions(){
	try{
	const response=await fetch('/api/tuning/servo/status');
	const positions=await response.json();
	if(!response.ok)throw Error(positions.error||'Could not load servo positions');
	servoForm.elements.storage_us.value=positions.storage_us;
	servoForm.elements.deployment_us.value=positions.deployment_us
	}catch(error){
	servoStatus.textContent=error.message||'Could not load saved servo positions'
	}
}
loadServoPositions();

const savePid=document.querySelector('#save-pid');
savePid.onclick=async()=>{
	if(!pidForm.reportValidity())return;
	savePid.disabled=true;
	let old=savePid.textContent;
	savePid.textContent='Saving...';
	msg.textContent='';
	try{
	let r=await fetch('/api/tuning/save',{method:'POST',body:new URLSearchParams(new FormData(pidForm))}),j=await r.json();
	if(!r.ok)throw Error(j.error);
	msg.textContent=j.message;
	savePid.textContent='Saved!';
	setTimeout(()=>savePid.textContent=old,1200)
	}catch(e){
	msg.textContent=e.message||'Connection failed'
	}finally{
	savePid.disabled=false;
	if(savePid.textContent==='Saving...')savePid.textContent=old
	}
};

const toggle=document.querySelector('#toggle');
function showState(on){
	toggle.textContent=`Grabber: ${on?'ON':'OFF'}`;
	toggle.classList.toggle('on',on);
	toggle.setAttribute('aria-pressed',on)
}
toggle.onclick=async()=>{
	toggle.disabled=true;
	try{
	let r=await fetch('/api/grabber',{method:'POST'}),s=await r.json();
	if(!r.ok)throw Error(s.error);
	showState(s.grabber_state)
	}catch(e){
	msg.textContent=e.message||'Connection failed'
	}finally{
	toggle.disabled=false
	}
};

async function status(){
	try{
	let r=await fetch('/api/status');
	if(!r.ok)throw Error('Status request failed');
	let s=await r.json();
	document.querySelector('#telemetry-lv').textContent=s.linear_velocity.toFixed(2);
	document.querySelector('#telemetry-av').textContent=s.angular_velocity.toFixed(2);
	document.querySelector('#telemetry-grabber').textContent=s.grabber_state?'ON':'OFF';
	document.querySelector('#telemetry-grabber').classList.toggle('on',s.grabber_state);
	document.querySelector('#battery').textContent=s.battery_voltage.toFixed(2)+' V';
	document.querySelector('#cell1').textContent=s.cell1.toFixed(2)+' V';
	document.querySelector('#cell2').textContent=s.cell2.toFixed(2)+' V';
	document.querySelector('#telemetry-connection').textContent='Live';
	document.querySelector('#telemetry-connection').classList.remove('offline');
	document.querySelector('#telemetry-connection').classList.add('connected')
	}catch(e){
	document.querySelector('#telemetry-connection').textContent='Offline';
	document.querySelector('#telemetry-connection').classList.remove('connected');
	document.querySelector('#telemetry-connection').classList.add('offline');
	msg.textContent='ESP32 connection lost'
	}
}
status();
setInterval(status,200);

const fftButton=document.querySelector('#fft-analyze');
const fftDownload=document.querySelector('#fft-download');
const fftStatus=document.querySelector('#fft-status');
const fftProgress=document.querySelector('#fft-progress');
const fftCanvas=document.querySelector('#fft-canvas');
const fftContext=fftCanvas.getContext('2d');
let lastSpectrum=[];
let lastSpectrumTarget='';
const SHOW_ESTIMATED_CUTOFF=true;
let estimatedCutoffHz=null;

function computeSpectrum(samples,sampleRate){
	if(samples.length<2||!Number.isFinite(sampleRate)||sampleRate<=0)throw Error('Not enough valid sensor samples');
	let size=1;
	while(size<samples.length)size*=2;
	const mean=samples.reduce((sum,value)=>sum+value,0)/samples.length;
	const real=new Float64Array(size);
	const imaginary=new Float64Array(size);
	for(let i=0;i<samples.length;i++){
	if(!Number.isFinite(samples[i]))throw Error('Sensor data contains an invalid sample');
	const hann=samples.length===1?1:0.5-0.5*Math.cos(2*Math.PI*i/(samples.length-1));
	real[i]=(samples[i]-mean)*hann
	}
	for(let i=1,j=0;i<size;i++){
		let bit=size>>1;
		for(;j&bit;bit>>=1)j^=bit;
		j^=bit;
		if(i<j){
		[real[i],real[j]]=[real[j],real[i]];
		[imaginary[i],imaginary[j]]=[imaginary[j],imaginary[i]]
		}
	}
	for(let length=2;length<=size;length<<=1){
		const angle=-2*Math.PI/length;
		const stepReal=Math.cos(angle),stepImaginary=Math.sin(angle);
		for(let start=0;start<size;start+=length){
		let twiddleReal=1,twiddleImaginary=0;
		for(let offset=0;offset<length/2;offset++){
			const even=start+offset,odd=even+length/2;
			const productReal=twiddleReal*real[odd]-twiddleImaginary*imaginary[odd];
			const productImaginary=twiddleReal*imaginary[odd]+twiddleImaginary*real[odd];
			real[odd]=real[even]-productReal;
			imaginary[odd]=imaginary[even]-productImaginary;
			real[even]+=productReal;
			imaginary[even]+=productImaginary;
			const nextReal=twiddleReal*stepReal-twiddleImaginary*stepImaginary;
			twiddleImaginary=twiddleReal*stepImaginary+twiddleImaginary*stepReal;
			twiddleReal=nextReal
		}
		}
	}
	const spectrum=[];
	for(let i=0;i<=size/2;i++){
	const magnitude=Math.hypot(real[i],imaginary[i])/size;
	spectrum.push({frequency:i*sampleRate/size,magnitude})
	}
	return spectrum
}

function drawSpectrum(spectrum){
	lastSpectrum=spectrum;
	const ratio=window.devicePixelRatio||1;
	const bounds=fftCanvas.getBoundingClientRect();
	fftCanvas.width=Math.max(1,Math.floor(bounds.width*ratio));
	fftCanvas.height=Math.max(1,Math.floor(bounds.height*ratio));
	fftContext.setTransform(ratio,0,0,ratio,0,0);
	const width=bounds.width,height=bounds.height;
	const left=48,right=12,top=12,bottom=32;
	const plotWidth=width-left-right,plotHeight=height-top-bottom;
	fftContext.clearRect(0,0,width,height);
	fftContext.font='12px system-ui';
	fftContext.strokeStyle='#344754';
	fftContext.fillStyle='#b8cbd3';
	fftContext.lineWidth=1;
	for(let tick=0;tick<=4;tick++){
	const y=top+plotHeight*tick/4;
	fftContext.beginPath();
	fftContext.moveTo(left,y);
	fftContext.lineTo(width-right,y);
	fftContext.stroke();
	fftContext.fillText(`${-20*tick} dB`,4,y+4)
	}
	if(!spectrum.length)return;
	const peak=Math.max(...spectrum.map(point=>point.magnitude),1e-12);
	fftContext.strokeStyle='#55d6be';
	fftContext.lineWidth=2;
	fftContext.beginPath();
	spectrum.forEach((point,index)=>{
	const decibels=Math.max(-80,20*Math.log10(Math.max(point.magnitude/peak,1e-12)));
	const x=left+plotWidth*index/(spectrum.length-1);
	const y=top+plotHeight*(-decibels/80);
	if(index===0)fftContext.moveTo(x,y);
	else fftContext.lineTo(x,y)
	});
	fftContext.stroke();
	if(SHOW_ESTIMATED_CUTOFF&&estimatedCutoffHz!==null&&spectrum.length){
		const sampleRate=50;
		const angularCutoff=2*Math.PI*estimatedCutoffHz/sampleRate;
		const cosCutoff=Math.cos(angularCutoff);
		const radicand=(cosCutoff*cosCutoff)-(4*cosCutoff)+3;
		const alpha=radicand>=0?cosCutoff-1+Math.sqrt(radicand):null;
		if(alpha!==null&&alpha>0&&alpha<=1){
			fftContext.fillStyle='#ffb86b';
			spectrum.forEach((point,index)=>{
				const omega=2*Math.PI*point.frequency/sampleRate;
				const cosine=Math.cos(omega);
				const magnitude=alpha/Math.sqrt(1+(1-alpha)*(1-alpha)-2*(1-alpha)*cosine);
				const decibels=Math.max(-80,20*Math.log10(Math.max(magnitude,1e-12)));
				const x=left+plotWidth*index/(spectrum.length-1);
				const y=top+plotHeight*(-decibels/80);
				fftContext.beginPath();
				fftContext.arc(x,y,2.5,0,2*Math.PI);
				fftContext.fill()
			})
		}
	}
	fftContext.fillStyle='#b8cbd3';
	fftContext.fillText('0 Hz',left,height-8);
	fftContext.textAlign='right';
	fftContext.fillText(`${spectrum[spectrum.length-1].frequency.toFixed(1)} Hz`,width-right,height-8);
	fftContext.textAlign='left'
}

fftButton.onclick=async()=>{
	fftButton.disabled=true;
	fftButton.textContent='Capturing and analyzing...';
	fftProgress.value=0;
	try{
	const target=document.querySelector('#dsp-target').value;
	const query=`?target=${encodeURIComponent(target)}`;
	const startResponse=await fetch(`/api/tuning/samples/start${query}`,{method:'POST'});
	const startResult=await startResponse.json();
	if(!startResponse.ok)throw Error(startResult.error||'Could not start sample capture');
	let result;
	while(true){
		await new Promise(resolve=>setTimeout(resolve,200));
		const response=await fetch(`/api/tuning/samples${query}`);
		result=await response.json();
		if(!response.ok)throw Error(result.error||'Could not retrieve sensor samples');
		if(result.state==='complete')break;
		if(result.state!=='capturing')throw Error('Sample capture stopped unexpectedly');
		fftProgress.value=result.sample_count;
		const percent=Math.floor(100*result.sample_count/result.sample_capacity);
		const secondsLeft=((result.sample_capacity-result.sample_count)/result.sample_frequency_hz).toFixed(1);
		fftStatus.textContent=`Sampling ${target}: ${percent}% (${secondsLeft}s remaining)`;
	}
	fftProgress.value=result.sample_count;
	if(result.sample_count!==512||result.samples.length!==512)throw Error('Capture did not return all 512 samples');
	const spectrum=computeSpectrum(result.samples,result.sample_frequency_hz);
	drawSpectrum(spectrum);
	lastSpectrumTarget=target;
	fftDownload.disabled=false;
	fftStatus.textContent=`Analyzed ${result.sample_count} ${result.target} samples at ${result.sample_frequency_hz} Hz.`;
	}catch(error){
	fftStatus.textContent=error.message||'FFT analysis failed'
	}finally{
	fftButton.disabled=false;
	fftButton.textContent='Capture samples and analyze FFT'
	}
};
fftDownload.onclick=()=>{
	const peak=Math.max(...lastSpectrum.map(point=>point.magnitude),1e-12);
	const rows=['Frequency (Hz),Magnitude,Relative magnitude (dB)',...lastSpectrum.map(point=>{
		const decibels=Math.max(-80,20*Math.log10(Math.max(point.magnitude/peak,1e-12)));
		return `${point.frequency},${point.magnitude},${decibels}`
	})];
	const blob=new Blob([rows.join('\r\n')],{type:'text/csv;charset=utf-8'});
	const url=URL.createObjectURL(blob);
	const link=document.createElement('a');
	link.href=url;
	link.download=`${lastSpectrumTarget}-fft-spectrum.csv`;
	document.body.append(link);
	link.click();
	link.remove();
	setTimeout(()=>URL.revokeObjectURL(url),1000)
};
window.addEventListener('resize',()=>drawSpectrum(lastSpectrum));
drawSpectrum([]);
</script>
)HTML";
