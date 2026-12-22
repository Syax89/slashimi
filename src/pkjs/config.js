module.exports = function (it, hasHeartRate) {
  function t(italian, english) { return it ? italian : english; }
  function options(list) { return list.map(function (l, i) { return { label: l, value: String(i) }; }); }
  var slab = options([t('Nascosto', 'Hidden'), t('Data', 'Date'), t('Batteria', 'Battery'), t('Passi', 'Steps')]);
  if (hasHeartRate) { slab.push({ label: t('Battito', 'Heart rate'), value: '4' }); }
  return [
    { type: 'heading', defaultValue: 'Slashimi' },
    { type: 'section', items: [
      { type: 'heading', defaultValue: t('Aspetto', 'Look') },
      { type: 'select', messageKey: 'Palette', defaultValue: '0', label: t('Colori', 'Colours'),
        options: options([t('Cambiano ogni minuto', 'New every minute'), t('Melone', 'Melon'), t('Celeste', 'Sky'), t('Glicine', 'Wisteria'),
          t('Limone', 'Lemon'), t('Lavanda', 'Lavender'), t('Menta', 'Mint')]) },
      { type: 'select', messageKey: 'Soft', defaultValue: '0', label: t('Intensità', 'Intensity'),
        options: options([t('Vivace', 'Vivid'), t('Tenue', 'Soft')]) },
      { type: 'toggle', messageKey: 'Dark', defaultValue: false, label: t('Tema scuro', 'Dark theme') }
    ] },
    { type: 'section', items: [
      { type: 'heading', defaultValue: t('Riquadri', 'Panels') },
      { type: 'select', messageKey: 'TopSlab', defaultValue: '1', label: t('In alto', 'Top'), options: slab },
      { type: 'select', messageKey: 'BottomSlab', defaultValue: '0', label: t('In basso', 'Bottom'), options: slab }
    ] },
    { type: 'section', items: [
      { type: 'heading', defaultValue: t('Taglio', 'Slash') },
      { type: 'select', messageKey: 'Animation', defaultValue: '0', label: t('Animazione', 'Animation'),
        options: options([t('Ogni minuto', 'Every minute'), t('Ogni ora', 'Every hour'), t('Mai', 'Never')]) },
      { type: 'select', messageKey: 'Speed', defaultValue: '1', label: t('Velocità', 'Speed'),
        options: options([t('Rapida', 'Fast'), t('Normale', 'Normal'), t('Lenta', 'Slow')]) },
      { type: 'toggle', messageKey: 'Shake', defaultValue: false, label: t('Scuoti per rivederla', 'Shake to replay'),
        description: t('Può consumare più batteria.', 'May use more battery.') }
    ] },
    { type: 'section', items: [
      { type: 'heading', defaultValue: t('Avvisi', 'Alerts') },
      { type: 'toggle', messageKey: 'BtVibe', defaultValue: false, label: t('Vibra se il telefono si scollega', 'Vibrate when the phone disconnects') }
    ] },
    { type: 'submit', defaultValue: t('Salva', 'Save') }
  ];
};
