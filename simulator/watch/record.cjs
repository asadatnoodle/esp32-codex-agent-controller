const fs=require('fs'),assert=require('assert');
let ops=[];
const env={sinf:Math.sin,cosf:Math.cos};
for(const name of ['box','pixel','line','dot','arc']) env[name]=(...args)=>ops.push([name,...args]);
const ui=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('.tools/dial-preview.wasm')),{env}).exports;
ui.__wasm_call_ctors();ui.init();ui.input(6,0,0);
let now=0;
function frame(delay,caption,pointer){
 now+=delay;ui.tick(now,1);ops=[];ui.draw();
 console.log(JSON.stringify([delay,caption,pointer,ops]));
}
function hold(delay,c){for(let i=0;i<delay/100;i++)frame(100,c)}
function tap(x,y,expected,c){
 ui.press(ui.target(x,y));frame(140,c,[x,y,9]);frame(140,c,[x,y,17]);
 ui.input(0,x,y);assert.equal(ui.page(),expected)
}
hold(1800,'Five agents working');
ui.input(7);hold(2100,'Timer tests finished');
ui.input(3);assert.equal(ui.waiting(),1);hold(3800,'Duo needs you');
tap(120,120,4,'Tap the eyes');
frame(1850,'One request at a time');
ui.input(3);assert.equal(ui.waiting(),2);assert.equal(ui.page(),4);
frame(2000,'A second request waits its turn');
tap(120,158,6,'Allow once');
frame(1300,'Duo can keep working');
tap(120,182,4,'Next request');
frame(1900,'SAEE needs you');
tap(120,201,5,'More options');
frame(1500,'Choose what happens next');
tap(120,143,6,'Save for later');
frame(1400,'Still in the queue');
tap(120,182,0,'Back to the eyes');
assert.equal(ui.waiting(),1);hold(3800,'One request still waiting');
