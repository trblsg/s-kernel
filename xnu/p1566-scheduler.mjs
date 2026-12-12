/* Exact pinned XNU source AFTER P12.5 timer observer; no scheduler selection or affinity changes. */
import fs from 'node:fs';
import crypto from 'node:crypto';
const p=process.argv[2];
if(!p)throw Error('usage: p1566-scheduler.mjs sched_prim.c');
let s=fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const hash=()=>crypto.createHash('sha256').update(s).digest('hex');
// fork.sh has already applied P12.5 to sched_prim.c. Never accept pristine or partially patched sources here.
const pin='a1f3e5cd2720bd6ef2906cef40380517a4074839ce4a271583059169dd6d0f8c';
const edits=[
['processor_t\nchoose_processor(\n','extern void hakios_p1566_remote_priority(processor_t processor);\nextern void hakios_p1566_placement_shadow(uint64_t idle,unsigned selected,int pri);\nprocessor_t\nchoose_processor(\n'],
['if ((thread->sched_pri < BASEPRI_RTQUEUES) || processor_is_fast_track_candidate_for_realtime_thread(pset, processor)) {\n\t\t\t\t\treturn processor;',
 'if ((thread->sched_pri < BASEPRI_RTQUEUES) || processor_is_fast_track_candidate_for_realtime_thread(pset, processor)) {\n\t\t\t\t\tif(thread->sched_pri<BASEPRI_RTQUEUES && thread->bound_processor==PROCESSOR_NULL)hakios_p1566_placement_shadow(pset->cpu_state_map[PROCESSOR_IDLE]&pset->primary_map&pset->recommended_bitmask&~pset->pending_AST_URGENT_cpu_mask,processor->cpu_id,thread->sched_pri);\n\t\t\t\t\treturn processor;'],
['int cpuid = lsb_first(idle_primary_map);\n\t\tif (cpuid >= 0) {\n\t\t\tprocessor = processor_array[cpuid];\n\t\t\treturn processor;',
 'int cpuid = lsb_first(idle_primary_map);\n\t\tif (cpuid >= 0) {\n\t\t\tprocessor = processor_array[cpuid];\n\t\t\tif(thread->bound_processor==PROCESSOR_NULL)hakios_p1566_placement_shadow(idle_primary_map,cpuid,thread->sched_pri);\n\t\t\treturn processor;'],
['processor_t processor = thread->last_processor;\n\n\t\tif (!lazy_update &&\n\t\t    processor != PROCESSOR_NULL &&',
 'processor_t processor = thread->last_processor;\n\n\t\tif(processor!=PROCESSOR_NULL && processor!=current_processor() && processor->active_thread==thread)hakios_p1566_remote_priority(processor);\n\t\tif (!lazy_update &&\n\t\t    processor != PROCESSOR_NULL &&']
];
if(s.includes('extern void hakios_p1566_placement_shadow')){
 let restored=s;for(const [old,next] of edits){if(restored.split(next).length!==2)throw Error('incomplete P1566 overlay');restored=restored.replace(next,old);}
 if(crypto.createHash('sha256').update(restored).digest('hex')!==pin)throw Error('P1566 modified overlay base');
 console.log('P1566 scheduler overlay already exact');process.exit(0);
}
if(hash()!==pin)throw Error('P1566 unexpected post-P125 pinned sched_prim.c '+hash());
for(const [old,next] of edits){if(s.split(old).length!==2)throw Error('P1566 ambiguous scheduler anchor');s=s.replace(old,next);}
fs.writeFileSync(p,s);
console.log('P1566 scheduler shadow and remote priority conservative accounting installed');
