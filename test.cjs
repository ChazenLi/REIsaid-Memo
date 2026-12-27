const http=require("node:http"),fs=require("node:fs"),cp=require("node:child_process");
const server=http.createServer((req,res)=>{
 let s="";req.on("data",v=>s+=v);req.on("end",()=>{
 if(req.url==='/v1/models' && req.method==='GET' && req.headers.authorization==='Bearer test-key')
   return res.end(JSON.stringify({data:[{id:'vision-test'},{id:'text-test'},{id:'text-test'},null,{id:5},{id:'bad\nname'}]}));
 if(!s) return res.writeHead(400).end();
 const {model,messages,reasoning_effort}=JSON.parse(s),data=messages[1].content;
 if(req.url!="/v1/chat/completions"||req.headers.authorization!=="Bearer test-key")return res.writeHead(401).end();
 const example=messages[0].content.includes("举一个例子");
 const deep=messages[0].content.includes("解读");
 if(model==='effort-test')return res.end(JSON.stringify({choices:[{message:{content:reasoning_effort??'default'}}]}));
 if(model==='unsupported')return res.writeHead(400).end('reasoning_effort is not supported');
 if(model==="denied")return res.writeHead(403).end();
 if(model==="offline")return req.socket.destroy();
 if(model==="gateway")return res.writeHead(502).end();
 if(model==="math-stream"){
 const sys=messages[0].content;
 if(!deep||!sys.includes("LaTeX")||!sys.includes("解释符号")||(!Array.isArray(data)&&data!=="Sample variance"))return res.writeHead(400).end();
 res.writeHead(200,{"Content-Type":"text/event-stream"});
 for(const content of ["样本数为 \\(n\\)，样本方差为\\[s^2=\\fr","ac{1}{n-1}\\sum_{i=1}^n (x_i-\\bar{x})^2","\\]"]){res.write("data: "+JSON.stringify({choices:[{delta:{content}}]})+"\n\n");}return res.end("data: [DONE]\n\n");
 }
 if(model==="streaming"){res.writeHead(200,{"Content-Type":"text/event-stream"}); for(const content of ["变构","调节"]){res.write("data: "+JSON.stringify({choices:[{delta:{content}}]})+"\n\n");} return res.end("data: [DONE]\n\n");} if(model==="fallback"&&JSON.parse(s).stream)return res.writeHead(400).end("stream unsupported"); if(model==="limited")return res.writeHead(429).end();
 let content="invalid";
 if((model==="text-test"||model==="fallback")&&data==="expression")content=example?"具体例子":deep?"英文解读":"选区";
 if(model==="text-test"&&data.includes("Gene expression increased.")&&JSON.parse(data).selection==="expression")content="表达";
 if(model==="vision-test"&&data[1].image_url.url.startsWith("data:image/png;base64,iVBOR"))content=example?"读图例子":deep?"图像解读":"图像";
 res.end(JSON.stringify({choices:[{message:{content}}]}));
 });
});
server.listen(0,"127.0.0.1",()=>{
 const child=cp.spawn((process.env.MINT_BIN||"build/REIsaid.exe"),[process.argv[2]||"--test",String(server.address().port)],
   {windowsHide:true,timeout:process.argv[2]?0:90000});
 console.log(child.pid);
 child.on("exit",(code,signal)=>{
   server.close();
   if(signal) console.error("Self-test interrupted or timed out",signal);
   console.log(code,process.argv[2]?"bench":fs.readFileSync("checks.log","utf8"));
   process.exitCode=code??1;
 });
});
