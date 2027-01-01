// Rasterize changed labels into the currently bound one-layer texture.
// The renderer applies sprite color, opacity, rotation and draw order.
addToLibrary({
  webUploadTextLine__deps: ['$UTF8ToString'],
  webUploadTextLine(utf8, height, maxSize) {
    const line = UTF8ToString(utf8);
    const canvas = document.createElement('canvas');
    const ctx = canvas.getContext('2d');
    const font = (height * 0.8) + 'px sans-serif';
    ctx.font = font;
    const size = ctx.measureText(line);
    const pad = Math.max(0, Math.ceil(size.actualBoundingBoxLeft));
    canvas.width = Math.min(maxSize,
                            Math.max(1, pad + Math.ceil(Math.max(size.width, size.actualBoundingBoxRight))));
    canvas.height = height;
    ctx.font = font;
    ctx.fillStyle = 'white';
    const baseline = (height + size.actualBoundingBoxAscent - size.actualBoundingBoxDescent) * 0.5;
    ctx.fillText(line, pad, baseline);
    const gl = Module.canvas.getContext('webgl2');
    gl.texImage3D(gl.TEXTURE_2D_ARRAY, 0, gl.RGBA8, canvas.width, height, 1, 0,
                  gl.RGBA, gl.UNSIGNED_BYTE, ctx.getImageData(0, 0, canvas.width, height).data);
    return canvas.width;
  }
});
