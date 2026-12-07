const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const m=fs.readFileSync(path.resolve(__dirname,'../../userland/src/metalvk/NativeBridgeMetalFrontend.mm'),'utf8').replace(/\r\n/g,'\n');
const h=fs.readFileSync(path.resolve(__dirname,'../metal/bridge/NativeMetalObjects.h'),'utf8').replace(/\r\n/g,'\n');
const a=m.indexOf('static bool p15371_same_render('),z=m.indexOf('static NBRenderPipeline *p15371_alias(',a);
const x=h.indexOf('struct NmbColorAttachment {'),y=h.indexOf('NmbRenderPipeline *nmb_render_pipeline_new(',x);
assert(a>=0&&z>a&&x>=0&&y>x);
fs.writeFileSync(process.argv[2],'#include <cstdint>\n#include <cstring>\n#include <cassert>\n#include <cstdio>\nstruct NmbFunction;\n'+h.slice(x,y)+m.slice(a,z)+
'int main(){NmbRenderPipelineDescriptor a{},b{};a.vertex=b.vertex=reinterpret_cast<NmbFunction*>(1);assert(p15371_same_render(a,b));b.fragment=reinterpret_cast<NmbFunction*>(2);assert(!p15371_same_render(a,b));b=a;b.colors[7].write_mask=1;assert(!p15371_same_render(a,b));b=a;b.attributes[30].offset=1;assert(!p15371_same_render(a,b));b=a;b.layouts[30].stride=1;assert(!p15371_same_render(a,b));b=a;b.rasterization=1;assert(!p15371_same_render(a,b));b=a;b.samples=4;assert(!p15371_same_render(a,b));b=a;b.depth_format=80;assert(!p15371_same_render(a,b));puts("PASS P15371 exact full bridge render descriptor");}\n');
