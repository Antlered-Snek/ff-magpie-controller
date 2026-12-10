#include "web_interface.h"

const char PAGE[] PROGMEM =
R"HTML(<!doctype html>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Magpie Tuning</title>
<style>
* {
  box-sizing: border-box;
}
body {
  margin: 0;
  padding: 14px;
  background: #101923;
  color: #edf4f7;
  font: 16px system-ui;
  max-width: 680px;
  margin: auto;
}
h1 {
  font-size: 1.4rem;
}
nav {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 5px;
}
button,
input {
  font: inherit;
}
button {
  padding: 10px 4px;
  border: 0;
  border-radius: 8px;
  background: #304451;
  color: white;
}
button.sel,
form button {
  background: #55d6be;
  color: #09241f;
  font-weight: 700;
}
section,
aside {
  margin-top: 12px;
  padding: 14px;
  background: #192632;
  border-radius: 12px;
}
section[hidden] {
  display: none;
}
label {
  display: block;
  margin: 10px 0;
  color: #b8cbd3;
}
#feedforward-field[hidden] {
  display: none;
}
input {
  display: block;
  width: 100%;
  padding: 10px;
  margin-top: 5px;
  background: #101923;
  color: white;
  border: 1px solid #49606c;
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
aside {
  position: sticky;
  top: 0;
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 6px;
  z-index: 1;
}
aside b {
  font-variant-numeric: tabular-nums;
}
.run {
  padding: 8px;
  margin-top: 10px;
  background: linear-gradient(90deg, #55d6be, #55d6be) no-repeat;
  background-size: 0 100%;
  color: #09241f;
  border-radius: 7px;
  transition: background-size linear;
}
#msg {
  min-height: 1em;
  color: #ff9a91;
}
#toggle {
  width: 100%;
  margin-top: 10px;
  padding: 12px;
  font-weight: 700;
  background: #8b3434;
}
#toggle.on {
  background: #267c54;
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
  background: #52636d;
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
  background: white;
  transition: transform .15s;
}
.direction input[type=checkbox]:checked {
  background: #267c54;
}
.direction input[type=checkbox]:checked:after {
  transform: translateX(22px);
}
</style>

<h1>Magpie Tuning</h1>
<button id="toggle" aria-pressed="false">Grabber: OFF</button>
<nav>
  <button class="sel" data-v="lin">Linear</button>
  <button data-v="ang">Angular</button>
  <button data-v="pwm">PWM</button>
  <button data-v="pid">Tuning</button>
</nav>

<aside>
  <strong>Telemetry</strong>
  <span>Linear velocity (m/s) <b id="telemetry-lv">0.00</b></span>
  <span>Angular velocity (deg/s) <b id="telemetry-av">0.00</b></span>
  <span>Grabber state <b id="telemetry-grabber">OFF</b></span>
  <span>Battery voltage <b id="battery">0.00 V</b></span>
  <span>Cell 1 <b id="cell1">0.00 V</b></span>
  <span>Cell 2 <b id="cell2">0.00 V</b></span>
</aside>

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

<section id="pid" hidden>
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
    <label id="feedforward-field">
      <span id="feedforward-label">Linear feedforward</span>
      <input name="kff" type="number" step="any" required>
    </label>
    <button>Update selected PID constants</button>
    <button type="button" id="save-pid">Save selected PID constants</button>
  </form>
  <p>Yaw correction tracks integrated gyrometer yaw in radians during each linear command and drives it toward zero.</p>
  <button id="gyro-calibrate" type="button" class="sel">Start gyrometer calibration</button>
  <p id="gyro-calibration-status" role="status"></p>
</section>

<p id="msg" role="status"></p>
<small>Update values to apply them now; save after tuning results are satisfactory.</small>

<script>
const buttons=[...document.querySelectorAll('nav button')];
const msg=document.querySelector('#msg');

buttons.forEach(b=>{
  b.onclick=()=>{
    buttons.forEach(x=>x.classList.toggle('sel',x===b));
    document.querySelectorAll('section').forEach(x=>x.hidden=x.id!==b.dataset.v)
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
  linear:'',
  angular:''
};
const feedforwardField=document.querySelector('#feedforward-field');

pidForm.elements.kp.oninput=()=>pidValues[pidForm.elements.mode.value][0]=pidForm.elements.kp.value;
pidForm.elements.ki.oninput=()=>pidValues[pidForm.elements.mode.value][1]=pidForm.elements.ki.value;
pidForm.elements.kd.oninput=()=>pidValues[pidForm.elements.mode.value][2]=pidForm.elements.kd.value;
pidForm.elements.kff.oninput=()=>feedforwardValues[pidForm.elements.mode.value]=pidForm.elements.kff.value;
pidModes.forEach(b=>b.onclick=()=>{
  let previousMode=pidForm.elements.mode.value;
  pidValues[previousMode]=[pidForm.elements.kp.value,pidForm.elements.ki.value,pidForm.elements.kd.value];
  if(previousMode!=='yaw')feedforwardValues[previousMode]=pidForm.elements.kff.value;
  pidModes.forEach(x=>x.classList.toggle('sel',x===b));
  pidForm.elements.mode.value=b.dataset.mode;
  pidForm.elements.kp.value=pidValues[b.dataset.mode][0];
  pidForm.elements.ki.value=pidValues[b.dataset.mode][1];
  pidForm.elements.kd.value=pidValues[b.dataset.mode][2];
  const usesFeedforward=b.dataset.mode!=='yaw';
  feedforwardField.hidden=!usesFeedforward;
  pidForm.elements.kff.required=usesFeedforward;
  if(usesFeedforward){
    pidForm.elements.kff.value=feedforwardValues[b.dataset.mode];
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
    feedforwardValues.linear=String(s.linear.kff);
    feedforwardValues.angular=String(s.angular.kff);
    const mode=pidForm.elements.mode.value;
    pidForm.elements.kp.value=pidValues[mode][0];
    pidForm.elements.ki.value=pidValues[mode][1];
    pidForm.elements.kd.value=pidValues[mode][2];
    if(mode!=='yaw')pidForm.elements.kff.value=feedforwardValues[mode]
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
    document.querySelector('#battery').textContent=s.battery_voltage.toFixed(2)+' V';
    document.querySelector('#cell1').textContent=s.cell1.toFixed(2)+' V';
    document.querySelector('#cell2').textContent=s.cell2.toFixed(2)+' V'
  }catch(e){
    msg.textContent='ESP32 connection lost'
  }
}
status();
setInterval(status,200);
</script>)HTML";
