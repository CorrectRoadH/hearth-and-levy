// Where the JavaScript version of TreeGen is: what `npm install` brought here, or the folder `src` of a copy that TREEGEN
// names.
import { pathToFileURL } from 'node:url'

export const TREEGEN = process.env.TREEGEN ? pathToFileURL(process.env.TREEGEN + '/').href : new URL('.', import.meta.resolve('threejs-tree-gen')).href
