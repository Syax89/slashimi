var Clay = require('@rebble/clay');
var keys = require('message_keys');
var buildConfig = require('./config');

function watch() {
  try { return Pebble.getActiveWatchInfo() || {}; } catch (e) { return {}; }
}

function makeClay() {
  var info = watch();
  var italian = /^it/i.test(info.language || '') || /^it/i.test((typeof navigator !== 'undefined' && navigator.language) || '');
  // Pebble Round 2 (gabbro) has no heart rate sensor
  return new Clay(buildConfig(italian, info.platform !== 'gabbro'), null, { autoHandleEvents: false });
}

Pebble.addEventListener('showConfiguration', function () {
  Pebble.openURL(makeClay().generateUrl());
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) { return; }
  var raw = makeClay().getSettings(e.response);
  var message = {};
  Object.keys(raw).forEach(function (k) { message[k] = Number(raw[k]) || 0; }); // selects return strings
  Pebble.sendAppMessage(message, function () {}, function () { console.log('Slashimi: settings not delivered'); });
});
