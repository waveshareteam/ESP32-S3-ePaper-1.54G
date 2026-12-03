// Run from the workspace root: node xiaozhi-esp32/scripts/test_network_web.js
const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const root=path.resolve(__dirname,'../../output/SD_CARD/HTML');
const ap=fs.readFileSync(path.join(root,'AP/script.min.js'),'utf8');
assert.equal(ap,fs.readFileSync(path.join(root,'STA/script.min.js'),'utf8'));
function environment(responses=[]) {
    const elements=new Map(),requests=[],canvases=[];
    const pixels=new Uint8ClampedArray(400*400*4);
    const colors=[[0,0,0],[255,255,255],[255,255,0],[255,0,0],[0,0,255],[0,255,0]];
    for(let p=0;p<400*400;p++) pixels.set([...colors[p%6],255],p*4);
    class TestImage {
        constructor(){this.naturalWidth=600;this.naturalHeight=300;}
        set src(value){this.url=value;Promise.resolve().then(()=>this.onload());}
    }
    const context={Uint8Array,Uint8ClampedArray,console,Date,Image:TestImage,
        setTimeout:resolve=>resolve(),
        fetch:async(url,options)=>{requests.push({url,options}); const value=responses.shift(); assert(value,'Unexpected fetch');return value;},
        document:{documentElement:{lang:'en'},title:'',querySelectorAll(){return [];},addEventListener(){},getElementById(id){
            if(!elements.has(id)) elements.set(id,{disabled:false,textContent:'',attributes:{},setAttribute(name,value){this.attributes[name]=value;}});return elements.get(id);
        },createElement(){
            const canvas={id:canvases.length,width:0,height:0,draws:[],rotations:[],
                toDataURL(){return `canvas:${this.id}:${this.width}x${this.height}`;}};
            const drawing={fillRect(){},translate(){},rotate(angle){canvas.rotations.push(angle);},
                drawImage(...args){canvas.draws.push(args);},getImageData(){return {data:pixels};},putImageData(){}};
            canvas.getContext=()=>drawing;canvases.push(canvas);return canvas;
        }}
    };
    vm.createContext(context);vm.runInContext(ap,context);
    return {context,pixels,elements,requests,canvases};
}
async function main(){
    let e=environment();
    e.context.setLanguage('en');
    assert.equal(e.context.document.documentElement.lang,'en');
    assert.equal(e.elements.get('Language_Button').textContent,'中文');
    assert.equal(e.elements.get('InputRotate_Button').textContent,'Rotate input: 0°');
    e.context.message('processing');
    e.context.setLanguage('zh');
    assert.equal(e.context.document.documentElement.lang,'zh-CN');
    assert.equal(e.elements.get('Language_Button').textContent,'English');
    assert(e.elements.get('Status_Text').textContent.includes('转换为六色'));
    e.context.setLanguage('en');
    const packed=e.context.packPixels(e.pixels,400,400,'STA');
    assert.equal(packed.length,80001);assert.equal(packed[0],1);
    assert.deepEqual([...packed.slice(1,7)],[0x01,0x23,0x56,0x01,0x23,0x56]);
    assert.equal(e.context.packPixels(e.pixels,400,400,'AP')[0],0);
    assert.throws(()=>e.context.packPixels(e.pixels,1600,1200,'AP'));
    assert.throws(()=>e.context.packPixels(e.pixels,400,400,'bad'));
    const transparent=new Uint8ClampedArray([255,0,0,0]);
    e.context.ditherPixels(transparent,1,1);assert.deepEqual([...transparent],[255,255,255,255]);
    const gray=new Uint8ClampedArray(400*400*4);
    for(let p=0;p<400*400;p++) gray.set([p%256,p%256,p%256,255],p*4);
    e.context.ditherPixels(gray,400,400);assert.equal(e.context.packPixels(gray,400,400,'AP').length,80001);
    const success=[{ok:true,text:async()=> 'accepted'},
                   {ok:true,json:async()=>({state:2,nextMode:1})},
                   {ok:true,json:async()=>({state:3,nextMode:1})}];
    e=environment(success);
    await vm.runInContext('processedCanvas={};currentMode="STA";sendImage()',e.context);
    assert.equal(e.requests[0].url,'/dataUP');assert.equal(e.requests[0].options.body.length,80001);
    assert.equal(e.requests[0].options.body[0],1);assert.equal(e.requests.length,3);
    assert(e.elements.get('Status_Text').textContent.includes('Display refresh complete'));
    e.context.setLanguage('zh');assert(e.elements.get('Status_Text').textContent.includes('屏幕刷新完成'));
    for(const response of [{ok:false,status:409,text:async()=> 'Screen is busy; wait for the current refresh'},
                           {ok:false,text:async()=> 'Invalid frame'}]) {
        e=environment([response]);
        await vm.runInContext('processedCanvas={};sendImage()',e.context);
        assert.equal(e.requests.length,1);assert(e.elements.get('Status_Text').textContent.startsWith('Transfer not completed'));
        e.context.setLanguage('zh');assert(e.elements.get('Status_Text').textContent.startsWith('发送未完成'));
        assert(!e.elements.get('Send_Button').disabled);
    }
    e=environment([{ok:true,text:async()=> 'accepted'},{ok:true,json:async()=>({state:4})}]);
    await vm.runInContext('processedCanvas={};sendImage()',e.context);
    assert(e.elements.get('Status_Text').textContent.includes('could not be saved'));
    e.context.setLanguage('zh');assert(e.elements.get('Status_Text').textContent.includes('保存失败'));
    // Input rotation must redraw the original colors and execute dithering.
    e=environment();
    vm.runInContext('originalImageURL="original-color-source";globalThis.ditherCount=0;globalThis.realDither=ditherPixels;ditherPixels=(...args)=>{ditherCount++;return realDither(...args)}',e.context);
    await e.context.rotateInput();
    assert.equal(e.context.ditherCount,1);
    const source=e.canvases[0],processed=e.canvases[1];
    assert.equal(source.width,300);assert.equal(source.height,600);
    assert.equal(source.draws[0][0].url,'original-color-source');
    assert.equal(e.elements.get('Image_Input').src,source.toDataURL());
    assert.equal(processed.draws[0][0],source);
    const inputPreview=e.elements.get('Image_Input').src;
    const outputBefore=e.elements.get('Image_Processed').src;
    e.context.rotateOutput();
    assert.equal(e.context.ditherCount,1,'Output rotation must not dither again');
    assert.equal(e.elements.get('Image_Input').src,inputPreview);
    assert.notEqual(e.elements.get('Image_Processed').src,outputBefore);
    const finalOutput=e.canvases.at(-1);
    assert.equal(finalOutput.draws[0][0],processed);
    assert.equal(finalOutput.rotations[0],Math.PI/2);
    e.context.setLanguage('zh');
    assert.equal(e.elements.get('InputRotate_Button').textContent,'输入旋转：90°');
    assert.equal(e.elements.get('OutputRotate_Button').textContent,'输出旋转：90°');
    assert.equal(e.elements.get('Image_Input').src,inputPreview);
    await e.context.rotateInput();assert.equal(e.context.ditherCount,2);
    assert.equal(e.canvases.at(-3).draws[0][0].url,'original-color-source','Never use the dithered preview as input');
    for(const mode of ['AP','STA']) {
        const html=fs.readFileSync(path.join(root,mode,'index.html'),'utf8');
        assert(html.includes('400×400'));assert(!html.includes('13_3'));assert(html.includes('lang="en"'));
        assert(html.includes('id="Language_Button"'));
        for(const match of html.matchAll(/data-i18n="(\w+)"/g)) {
            for(const language of ['en','zh']) {
                e.context.setLanguage(language);assert.notEqual(e.context.tr(match[1]),match[1]);
            }
        }
        for(const name of ['index.html','script.min.js','bootstrap.min.css','bootstrap.min.js','styles.min.css','placeholder.svg']) {
            assert(fs.statSync(path.join(root,mode,name)).size>0);
        }
    }
    console.log('PASS: bilingual AP/STA UI, translated live status/errors, original-image rotation and re-dithering, output-only rotation, 80001-byte protocol and refresh polling');
}
main().catch(error=>{console.error(error);process.exitCode=1;});
