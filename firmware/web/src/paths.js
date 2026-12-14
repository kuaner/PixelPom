// The normal site uses same-origin paths. The portable file fills this table
// with data URLs so Chrome never needs to fetch a second file from disk.
export const local = location.protocol === 'file:'
export const asset = (path) => window.pixelPomFiles?.[path] ?? path
