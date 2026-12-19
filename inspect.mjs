import {analyze} from './core.mjs'
import {readFileSync,statSync} from 'node:fs'
try{
 const path=process.argv[2]
 if(!path)throw Error('Usage: node inspect.mjs <build.exe>')
 if(statSync(path).size>2099200)throw Error('File exceeds RAM plus header')
 const {report}=analyze(readFileSync(path))
 console.log(JSON.stringify(report,null,2))
 if(report.issues.length)process.exitCode=1
}catch(e){console.error(e.message);process.exitCode=2}
