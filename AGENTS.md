# BB Pets

## Git and releases

The owner authorizes Git writes in this repository, including commits, pushes to `origin/master`, tags, and publishing GitHub releases with their build artifacts. These actions have standing approval for BB Pets. Keep unrelated user changes out of commits.

Commit each completed piece of work separately. Use a short subject and a body describing the change, relevant notes, and verification. Push completed changes to `origin` unless the user asks to keep them local.

For Windows releases, update the version in `package.json` and `package-lock.json`. Run `npm run typecheck`, `npm test`, `npm run package`, and `npm run test:overlay`. Check the packaged files before publishing.

Use `npm run release:tag` on the committed source. BB builds the TypeScript entries during a Git install and needs the native executable in the tagged tree. The release tag points to a child of the source commit with `bin/bb-pets.exe` added. Keep generated binaries out of `master`.

Push the source and the new tag, publish the matching Windows ZIP as a GitHub release, and verify the tag, release asset, and managed BB installation. Preserve existing published tags.
