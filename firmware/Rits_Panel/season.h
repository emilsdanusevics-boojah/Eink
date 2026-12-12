// What is in season in Latvia, month by month (local, or stored from the autumn harvest).
#pragma once

struct SeasonMonth { const char *veg, *fruit, *other; };
const SeasonMonth SEASON[12] = {
  {"kartupeļi, burkāni, bietes, kāposti, sīpoli, ķiploki, selerijas, kāļi",
   "glabātie āboli, dzērvenes", "skābēti kāposti, medus, siļķe"},
  {"kartupeļi, burkāni, bietes, kāposti, sīpoli, selerijas, mikrozaļumi",
   "glabātie āboli, dzērvenes", "skābēti kāposti, pelēkie zirņi, pupas"},
  {"kartupeļi, burkāni, bietes, kāposti, sīpolloki no siltumnīcas",
   "glabātie āboli", "bērzu sula, pirmās nātres"},
  {"redīsi, sīpolloki, spināti no siltumnīcas, rabarberi",
   "rabarberi", "bērzu sula, nātres, gārsa"},
  {"redīsi, salāti, spināti, sparģeļi, dilles, rabarberi",
   "pirmās siltumnīcas zemenes", "skābenes, nātres, gārsa, lāču ķiploki"},
  {"jaunie kartupeļi, gurķi, redīsi, salāti, zaļie zirņi, kāļrābji, sparģeļi",
   "zemenes, meža zemenes, ķirši, pirmās jāņogas", "skābenes, pirmās gailenes"},
  {"kartupeļi, gurķi, tomāti, cukini, ziedkāposti, pupiņas, zirņi, dilles",
   "mellenes, avenes, jāņogas, upenes, ērkšķogas, ķirši", "gailenes, baravikas"},
  {"tomāti, gurķi, kukurūza, cukini, paprika, kāposti, sīpoli, ķiploki",
   "plūmes, agrie āboli, bumbieri, avenes, kazenes, pirmās brūklenes", "baravikas, gailenes, bekas"},
  {"ķirbji, kāposti, burkāni, bietes, kartupeļi, ziedkāposti, brokoļi",
   "āboli, bumbieri, plūmes, brūklenes, dzērvenes, smiltsērkšķi", "baravikas, rudmieses, medus"},
  {"ķirbji, kāposti, kāļi, pastinaki, burkāni, bietes, topinambūri",
   "āboli, dzērvenes, pīlādži, smiltsērkšķi", "bekas, lazdu rieksti"},
  {"kāposti, burkāni, bietes, ķirbji, pastinaki, selerijas, puravi",
   "āboli, dzērvenes", "skābēti kāposti, medus"},
  {"kartupeļi, kāposti, burkāni, bietes, ķirbji, sīpoli, puravi",
   "glabātie āboli, dzērvenes", "skābēti kāposti, pelēkie zirņi, medus"},
};
