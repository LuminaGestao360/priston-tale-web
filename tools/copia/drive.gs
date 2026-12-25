// Copia diaria das contas do Eternal Priston Tales (copia.md). Roda na sua conta Google: recebe a copia que a VPS
// manda todo dia, guarda na pasta abaixo do seu Drive e avisa por e-mail se ela parar de chegar.
var PASTA = 'Copias do Eternal Priston';

function doGet() { return ContentService.createTextOutput('No ar. Copie o endereco desta pagina e cole na VPS.'); }

function doPost(e) {
  var trava = LockService.getScriptLock(), r;
  trava.waitLock(120000);
  try { r = atender(JSON.parse(e.postData.contents)); }
  catch (erro) { r = { ok: false, erro: String(erro) }; }
  finally { trava.releaseLock(); }
  return ContentService.createTextOutput(JSON.stringify(r)).setMimeType(ContentService.MimeType.JSON);
}

function atender(p) {
  var guarda = PropertiesService.getScriptProperties(), chave = guarda.getProperty('chave');
  if (!/^[0-9a-f]{64}$/.test(p.chave || '')) return { ok: false, erro: 'chave' };
  if (!chave) {                                   // a primeira VPS que falar com este endereco vira a dona dele
    guarda.setProperty('chave', p.chave);
    guarda.setProperty('ultima', String(Date.now()));
    ScriptApp.newTrigger('vigiar').timeBased().everyDays(1).create();
  } else if (chave !== p.chave) return { ok: false, erro: 'chave' };

  if (p.acao === 'fim') {
    guarda.setProperty('ultima', String(Date.now()));
    guarda.deleteProperty('avisado');
    return { ok: true, apagadas: limpar() };
  }
  if (p.acao === 'lista') return { ok: true, nomes: arquivos().map(function (f) { return f.getName(); }).sort() };
  if (!dia(p.nome)) return { ok: false, erro: 'nome' };
  if (p.acao === 'guardar') {
    var dados = Utilities.base64Decode(p.dados);
    if (md5(dados) !== p.md5) return { ok: false, erro: 'chegou incompleta' };
    if (pasta().getFilesByName(p.nome).hasNext()) return { ok: false, erro: 'ja existe' };
    pasta().createFile(Utilities.newBlob(dados, 'application/octet-stream', p.nome));
    return { ok: true };
  }
  if (p.acao === 'baixar') {
    var achados = pasta().getFilesByName(p.nome);
    if (!achados.hasNext()) return { ok: false, erro: 'nao achei' };
    var b = achados.next().getBlob().getBytes();
    return { ok: true, md5: md5(b), dados: Utilities.base64Encode(b) };
  }
  return { ok: false, erro: 'acao' };
}

function pasta() {
  var guarda = PropertiesService.getScriptProperties(), id = guarda.getProperty('pasta');
  if (id) { try { var f = DriveApp.getFolderById(id); if (!f.isTrashed()) return f; } catch (erro) {} }
  var nova = DriveApp.createFolder(PASTA);
  guarda.setProperty('pasta', nova.getId());
  return nova;
}
function arquivos() {
  var lista = [], i = pasta().getFiles();
  while (i.hasNext()) { var f = i.next(); if (dia(f.getName())) lista.push(f); }
  return lista;
}
function dia(nome) {
  var m = /^contas-(\d{4}-\d\d-\d\d)-\d{6}\.tgz\.p\d\d$/.exec(nome || '');
  return m && m[1];
}
function md5(b) {
  return Utilities.computeDigest(Utilities.DigestAlgorithm.MD5, b).map(function (x) { return ('0' + (x & 255).toString(16)).slice(-2); }).join('');
}

// Ficam as copias dos ultimos 30 dias e a primeira de cada mes por um ano. As outras vao para a lixeira do Drive.
function limpar() {
  var lista = arquivos(), dias = {}, meses = {}, n = 0;
  lista.forEach(function (f) { dias[dia(f.getName())] = 1; });
  var ordem = Object.keys(dias).sort(), ultimos = ordem.slice(-30);
  ordem.forEach(function (d) { var m = d.slice(0, 7); if (!meses[m]) meses[m] = d; });
  var fica = {};
  ultimos.forEach(function (d) { fica[d] = 1; });
  Object.keys(meses).sort().slice(-12).forEach(function (m) { fica[meses[m]] = 1; });
  lista.forEach(function (f) { if (!fica[dia(f.getName())]) { f.setTrashed(true); n++; } });
  return n;
}

// Todo dia: mais de 2 dias sem copia completa, um e-mail (e outro a cada semana, enquanto continuar assim).
function vigiar() {
  var guarda = PropertiesService.getScriptProperties(), agora = Date.now(), DIA = 86400000;
  var dias = Math.floor((agora - Number(guarda.getProperty('ultima') || agora)) / DIA);
  if (dias < 2 || agora - Number(guarda.getProperty('avisado') || 0) < 7 * DIA) return;
  MailApp.sendEmail(Session.getEffectiveUser().getEmail(), 'Eternal Priston: a copia das contas parou',
    'Faz ' + dias + ' dias que a VPS nao manda a copia das contas para o seu Drive. Mostre esta mensagem para o Claude.');
  guarda.setProperty('avisado', String(agora));
}
