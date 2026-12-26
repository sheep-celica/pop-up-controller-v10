R"label(
(() => {
  const values = document.getElementById('unit').dataset;
  const canvas = document.createElement('canvas');
  canvas.width = 295;
  canvas.height = 354;
  const ctx = canvas.getContext('2d');
  ctx.fillStyle = 'white';
  ctx.fillRect(0, 0, 295, 354);
  ctx.fillStyle = 'black';
  ctx.textBaseline = 'middle';

  function text(value, x, y, size, width, centered = false) {
    ctx.textAlign = centered ? 'center' : 'left';
    do {
      ctx.font = 'bold ' + size-- + 'px Arial, sans-serif';
    } while (size >= 8 && ctx.measureText(value).width > width);
    ctx.fillText(value, x, y, width);
    return Math.min(width, ctx.measureText(value).width);
  }

  function wifiField(value) {
    return value.replace(/[\\;,":]/g, '\\$&');
  }

  // Draw the portrait Wi-Fi sticker rotated into the upper half.
  ctx.save();
  ctx.translate(0, 177);
  ctx.rotate(-Math.PI / 2);
  qrcode.stringToBytes = qrcode.stringToBytesFuncs['UTF-8'];
  const qr = qrcode(0, 'M');
  qr.addData('WIFI:T:WPA;S:' + wifiField(values.ssid) + ';P:' + wifiField(values.password) + ';;');
  qr.make();
  const count = qr.getModuleCount();
  const dot = Math.floor(161 / (count + 4));
  const left = Math.floor((177 - count * dot) / 2);
  for (let row = 0; row < count; row++) {
    for (let col = 0; col < count; col++) {
      if (qr.isDark(row, col)) ctx.fillRect(left + col * dot, 8 + (row + 2) * dot, dot, dot);
    }
  }
  const y = 12 + (count + 4) * dot;
  ctx.fillRect(8, y, 161, 2);
  text('SSID:', 8, y + 11, 10, 161);
  const split = values.ssid.lastIndexOf(' ');
  const lines = split > 0 ? [values.ssid.slice(0, split), values.ssid.slice(split + 1)] : [values.ssid];
  lines.forEach((line, i) => text(line, 8, y + 26 + i * 16, 15, 161));
  ctx.fillRect(8, y + 52, 161, 2);
  text('PASSWORD:', 8, y + 63, 10, 161);
  text(values.password, 8, y + 79, 17, 161);
  ctx.fillRect(8, 259, 161, 2);
  text('http://controller.local/', 88, 274, 12, 161, true);
  ctx.restore();

  ctx.translate(0, 177);
  ctx.beginPath();
  if (ctx.roundRect) ctx.roundRect(8, 8, 279, 38, 8);
  else ctx.rect(8, 8, 279, 38);
  ctx.fill();
  ctx.fillStyle = 'white';
  text('POP-UP CONTROLLER V10', 147, 28, 21, 267, true);
  ctx.fillStyle = 'black';
  text('T18 TOYOTA CELICA', 147, 64, 18, 279, true);
  const width = text('SN ' + values.serial, 147, 106, 30, 237, true);
  const rule = Math.floor((295 - width) / 2) - 23;
  ctx.fillRect(16, 104, rule, 3);
  ctx.fillRect(279 - rule, 104, rule, 3);
  text('MADE IN CZECHIA', 147, 155, 17, 279, true);

  document.getElementById('image').value = canvas.toDataURL('image/png');
  document.getElementById('label-job').submit();
})();
)label"
