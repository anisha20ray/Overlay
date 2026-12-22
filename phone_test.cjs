const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const js=fs.readFileSync('phone.html','utf8').split('<script>')[1].split('</script>')[0];
let active,under,timers=new Map(),sent=[],sockets=0;
function timer(f,t){timers.set(t,f);return t}
const elements={};
for(const id of ['audio','center','up','down','left','right','clear','opacity','percent','abort','signal','gesture','stop','listen','send','wm','wp','hm','hp','through','shot','pad','box'])elements[id]={setAttribute(){},classList:{toggle(){}},setPointerCapture(){},hasPointerCapture(){return true}};
const context={
 WebSocket:class{
  constructor(){active=this;sockets++;this.readyState=1;this.bufferedAmount=0}
  send(data){sent.push(JSON.parse(data))}
  close(){this.readyState=3}
 },
 location:{host:'192.168.137.1:8765',pathname:'/c/example'},
 window:{addEventListener(){}},
 document:{getElementById:id=>elements[id],querySelectorAll:()=>[],elementFromPoint:()=>under},
 setTimeout:timer,setInterval:timer,clearInterval:id=>timers.delete(id),clearTimeout:id=>timers.delete(id)
};
vm.runInNewContext(js,context);
active.onopen();sent.length=0;
active.onmessage({data:'Ready|On|44|1|7'});
assert.equal(elements.opacity.value,'44');assert.equal(elements.abort.hidden,false);
assert.match(elements.abort.textContent,/7s/);assert.match(elements.through.textContent,/2 more/);
elements.abort.onclick();assert.equal(sent.pop().op,'cancelExit');
active.onmessage({data:'Ready|Off|80|0|0'});assert.equal(elements.abort.hidden,true);
elements.opacity.value='22';elements.opacity.oninput();assert.deepEqual(sent.pop(),{op:'opacity',value:22});
elements.wp.onpointerdown({});assert.equal(sent.length,1);assert.equal(sent[0].value,'w+');
timers.get(350)();timers.get(60)();assert.equal(sent[1].value,'w+');
elements.wp.onpointermove({});assert(!timers.has(60));
elements.hm.onpointerdown({});elements.hm.onpointerup();assert.equal(sent[2].value,'h-');assert(!timers.has(350));
elements.pad.onpointerdown({target:elements.pad,clientY:120});
elements.pad.onpointermove({target:elements.pad,clientY:80});assert.equal(sent[3].value,80);
elements.box.value='';elements.send.onclick();assert.deepEqual(sent[4],{op:'ask',value:''});
elements.listen.onclick();assert.equal(sent[5].op,'listen');
elements.box.value='unsent';elements.stop.onclick();assert.deepEqual(sent[6],{op:'ask',value:''});assert.equal(elements.box.value,'unsent');
elements.shot.onclick();elements.through.onclick();assert.equal(sent[7].op,'shot');assert.equal(sent[8].op,'through');
elements.clear.onclick();assert.deepEqual(sent.pop(),{op:'clear'});assert.equal(elements.box.value,'unsent');
for(const direction of ['Up','Left','Right','Down']){
 const b=elements[direction.toLowerCase()];
 b.onpointerdown({});assert.deepEqual(sent.pop(),{op:'move',value:direction});
 timers.get(350)();timers.get(60)();assert.equal(sent.pop().value,direction);
 b.onpointerup();assert(!timers.has(60));
}
elements.center.onclick();assert.deepEqual(sent.pop(),{op:'visibility'});
active.onmessage({data:'Ready|Off|80|0|0|hidden'});assert.equal(elements.center.textContent,'Show');
elements.center.onclick();assert.deepEqual(sent.pop(),{op:'visibility'});
active.onmessage({data:'Ready|Off|80|0|0|visible'});assert.equal(elements.center.textContent,'Hide');
elements.box.value='a';elements.box.oninput({});assert.deepEqual(sent.pop(),{op:'draft',value:'a'});
elements.audio.onclick();assert.deepEqual(sent.pop(),{op:'audioSource',value:'Sarvam'});active.readyState=3;active.onclose();elements.box.value='abc';elements.box.oninput({});
timers.get(1500)();assert.equal(sockets,2);active.onopen();
assert.deepEqual(sent.pop(),{op:'draft',value:'abc'});
elements.box.value='hello';elements.send.onclick();const submission=sent.pop();
assert.equal(submission.value,'hello');assert.ok(submission.requestId>0);
const ack=id=>active.onmessage({data:'Send clicked|Off|80|0|0|visible|0|350|60|3|'+id});
ack(0);assert.equal(elements.box.value,'hello');
ack(submission.requestId);assert.equal(elements.box.value,'');
elements.box.value='next';elements.send.onclick();const next=sent.pop();
elements.box.value='new edit';elements.box.oninput({});ack(next.requestId);
assert.equal(elements.box.value,'new edit');
console.log('Phone controls and reconnect passed');

