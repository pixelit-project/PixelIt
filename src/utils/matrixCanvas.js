export const matrixPixelStyle = { rectWidth: 12, rectHeight: 12, padding: 1 };

export function matrixCanvasSize({ cols, rows, rectWidth, rectHeight, padding }) {
    return {
        width: Math.ceil(cols * (rectWidth + padding) - padding),
        height: Math.ceil(rows * (rectHeight + padding) - padding),
    };
}

export function drawMatrix(ctx, { cols, rows, rectWidth, rectHeight, padding }, colorAt) {
    ctx.fillStyle = '#222';
    ctx.fillRect(0, 0, ctx.canvas.width, ctx.canvas.height);
    for (let row = 0; row < rows; row++) {
        for (let col = 0; col < cols; col++) {
            ctx.fillStyle = colorAt(row * cols + col);
            ctx.fillRect(col * (rectWidth + padding), row * (rectHeight + padding), rectWidth, rectHeight);
        }
    }
}
