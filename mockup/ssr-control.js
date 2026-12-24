/* Modelo didactico del PI/PID y autotune. No mide ni configura el ESP32. */
(function(root,factory) {
    if(typeof module==='object' && module.exports) module.exports=factory();
    else root.HornoSsr=factory();
}(typeof globalThis!=='undefined'?globalThis:this,function() {
    'use strict';
    const names=['HISTERESIS','PI','PID'];
    const empty=()=>({mode:0,kuMilli:0,periodMs:0,temperature:0});
    const calibrated=s=>s && Number.isInteger(s.kuMilli) && s.kuMilli>=100 && s.kuMilli<=1000000 && Number.isInteger(s.periodMs) && s.periodMs>=20000 && s.periodMs<=1800000 && Number.isInteger(s.temperature) && s.temperature>=30 && s.temperature<=75;
    const valid=s=>s && [0,1,2].includes(s.mode) && (calibrated(s) || (s.mode===0 && s.kuMilli===0 && s.periodMs===0 && s.temperature===0));
    const gains=s=>({kp:s.kuMilli/1000/(s.mode===2?2.2:3.2),ti:s.periodMs/1000*2.2,td:s.mode===2?s.periodMs/1000/6.3:0});
    const clamp=x=>Math.max(0,Math.min(100,x));
    class Regulator {
        constructor(now=0) { this.reset(now); }
        reset(now) { this.armed=now; this.stamp=null; this.window=null; this.integral=0; this.slope=0; this.previous=0; this.power=0; this.latched=0; }
        update(now,actual,target,s) {
            if(!valid(s) || !calibrated(s) || !s.mode || !Number.isFinite(actual)) { this.reset(now); return false; }
            if(now-this.armed<10000) return false;
            if(actual>=target+2) this.power=this.latched=0;
            const interval=this.stamp===null?0:now-this.stamp;
            if(this.stamp!==null && interval>3000) { this.reset(now); return false; }
            if(this.stamp===null || interval>=800) {
                const {kp,ti,td}=gains(s), error=target-actual, dt=this.stamp===null?0:interval/1000;
                if(dt) this.slope+=dt/(dt+Math.max(1,td/10))*((actual-this.previous)/dt-this.slope);
                const p=kp*error,d=kp*td*this.slope,candidate=clamp(this.integral+kp/ti*error*dt),raw=p+candidate-d;
                if((raw>=0 && raw<=100) || (raw>100 && error<0) || (raw<0 && error>0)) this.integral=candidate;
                this.power=actual>=target+2?0:clamp(p+this.integral-d);
                this.previous=actual; this.stamp=now;
            }
            if(this.window===null) { this.window=now; this.latched=this.power; }
            const position=now-this.window;
            if(position>=2000) { this.window+=position-position%2000; this.latched=this.power; }
            if(this.power<=0) this.latched=0;
            return now-this.window<2000*this.latched/100;
        }
    }
    class Tuner {
        constructor() { this.state='None'; this.cycles=0; this.target=60; this.result=empty(); }
        running() { return this.state==='Running'; }
        start(now,actual,target) {
            if(this.running() || !Number.isFinite(actual) || target<30 || target>75 || actual>target-2) return false;
            Object.assign(this,{state:'Running',target,since:now,leg:now,stamp:null,heat:true,reached:false,initial:actual,largest:actual,cycles:0,amplitudes:[],periods:[],result:empty()});
            return true;
        }
        abort(reason='Cancelled') { if(this.running()) { this.state=reason; this.heat=false; } }
        update(now,actual) {
            if(!this.running()) return false;
            this.largest=Math.max(this.largest,actual);
            if(!Number.isFinite(actual) || (this.stamp!==null && now-this.stamp>3000)) this.abort('Sensor');
            else if(actual>=83 || actual>=this.target+8) this.abort('Limit');
            else if(now-this.since>=2700000 || now-this.leg>=900000) this.abort('Timeout');
            else if(now-this.since>=180000 && this.largest-this.initial<1) this.abort('NoResponse');
            if(!this.running() || now-this.since<10000) return false;
            if(this.stamp===null || now-this.stamp>=800) {
                this.stamp=now;
                if(this.reached) { this.peak=Math.max(this.peak,actual); this.trough=Math.min(this.trough,actual); }
                if(this.heat && actual>=this.target+.5) {
                    this.heat=false; this.leg=now;
                    if(this.reached) {
                        if(this.cycles>0) { this.amplitudes.push((this.peak-this.trough)/2); this.periods.push(now-this.cycleAt); }
                        this.cycles++;
                        if(this.cycles===5) this.finish();
                    }
                    this.reached=true; this.cycleAt=now; this.peak=this.trough=actual;
                } else if(!this.heat && actual<=this.target-.5) { this.heat=true; this.leg=now; }
            }
            return this.running() && this.heat;
        }
        finish() {
            const a=this.amplitudes.reduce((s,v)=>s+v,0)/4,p=this.periods.reduce((s,v)=>s+v,0)/4;
            if(a<0.7 || p<20000 || p>1800000 || this.amplitudes.some(v=>Math.abs(v-a)>a*.25) || this.periods.some(v=>Math.abs(v-p)>p*.25)) { this.abort('Unstable'); return; }
            this.result={mode:1,kuMilli:Math.round(200000/(Math.PI*a)),periodMs:Math.round(p),temperature:this.target};
            this.state=valid(this.result)?'Ready':'Unstable'; this.heat=false;
        }
    }
    const tuneNames={None:'SIN SINTONIZAR',Running:'SINTONIZANDO',Ready:'LISTO: GUARDAR',Saved:'CONTROL GUARDADO',Cancelled:'CANCELADO',Sensor:'FALLO DE SENSOR',Limit:'LIMITE TEMPERATURA',NoResponse:'SIN RESPUESTA',Timeout:'TIEMPO AGOTADO',Unstable:'SIN ESTABILIDAD'};
    return {names,empty,calibrated,valid,gains,Regulator,Tuner,tuneNames};
}));
