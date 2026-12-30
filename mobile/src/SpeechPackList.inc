// Written by mobile/tools/speech-pack-list.py; not edited by hand. Above each
// file, where its maker has it: the app fetches it from its own address
// (SpeechPacks.cpp), under the name here and .gz.
constexpr PackFile kFiles[] = {
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/silero_vad.onnx.gz
    {"vad.onnx",
     1936861, "4f4fd094f7d05a852d037c5c190c91fd2c0b87047f4f788da63ad7322e7fbc13",
     2204103, "f6f4407b41e05e277e7f5cfd9b9ae957b1dfe763c6076a934734c0b448e09b31"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/nl-sv-no-da-is-af.tzf.gz
    {"asr-nl-sv-no-da-is-af.tzf",
     38278216, "f3953e13b986071c11fc333ae6d9ca973fc0a67e9364fb5203e4ac7082e8d234",
     42774575, "e1e95c3cee91f2c3f812ef772588260b91312858924b791976af831baa1604be"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/af-en/next26_HIyjLJaNReijN0eJouAJBw/exported/model.afen.intgemm.alphas.bin.gz
    {"mt-af.bin",
     23479680, "0346a8b3e3a0d9fbe65012b80d2d56c1ce027725b4065442c7eeda635b606def",
     31561787, "d43baa7ab565a6cdc2bc230a4ab6fcaf7b4a871e53e42cc7128e55871ef36086"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/af-en/next26_HIyjLJaNReijN0eJouAJBw/exported/vocab.afen.spm.gz
    {"mt-af.spm",
     408581, "3fb78ba5b6965c131c6437a3862e20540121b5cd5b2c7e8aa1760f2e780926ed",
     809319, "b103314260d3979df36ad51a51095d81f5b306619a2543451617959822edacda"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/ar.tzf.gz
    {"asr-ar.tzf",
     31288180, "ab77dcb6a17fd2b4b0d0ecf1534f6b1147ab28dbabcd6e5a4c4340bdd5eeb4e3",
     47732701, "9d7104277ee5cb5e6e2b66ad135ea1eea841ea43b1eb4108227e1ad47bcfaf41"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ar-en/retrain_base-memory_X9fDxFreTOCslPKzb1CXTg/exported/model.aren.intgemm.alphas.bin.gz
    {"mt-ar.bin",
     23224456, "31e032a402a8463a1e19c8e355529f73c0732926b22b1eadc8bade39ecc23a80",
     31561787, "7b7af0282dc5f4d8805b9a298c2fa828967e3f09ca10f1942ebeea0b2cfc12fa"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ar-en/retrain_base-memory_X9fDxFreTOCslPKzb1CXTg/exported/vocab.aren.spm.gz
    {"mt-ar.spm",
     416700, "c379c52857c2f0886ae52a255ac770e5992524782ee20bb0966deca079e9595f",
     860035, "51b4ee3f828d10015464523d0b4f5a6c086b0b2a9bde716a581001cf6c260366"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/bg-sr-hr-bs-sl-mk.tzf.gz
    {"asr-bg-sr-hr-bs-sl-mk.tzf",
     36792910, "5a0818f88129b4ca15a6e5684901329a056661d9b8b8025d69ac8bb242d9d189",
     41178617, "e368b3d48c6cf6d33f7b601eda3eed32c29240ac84ee03950daedcc41e4f9eb3"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/bg-en/retrain_hr_WvwHu4k6TgmJ2YTvL4Mu2g/exported/model.bgen.intgemm.alphas.bin.gz
    {"mt-bg.bin",
     22399269, "7a16f2855a4d046f77deaa16105338bc29ed42d6eebd8a26908ea7e1da60b736",
     31561787, "78f7e6e1435cc2d4a29cf597f493187fe29ddb9ce9d3766c287e2e6d37052d01"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/bg-en/retrain_hr_WvwHu4k6TgmJ2YTvL4Mu2g/exported/vocab.bgen.spm.gz
    {"mt-bg.spm",
     434940, "405926c43e22c5eaaef6316c545dfbcf4017f492366a09b2c029921c6651b05d",
     922482, "4bafad5fcc0e771ed82233d1e99d69dcb96487b430702f7e688615c8a61f3df4"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/zh.tzf.gz
    {"asr-zh.tzf",
     37248428, "533cd1ccf30fc6f4e0308dfa81f80f0323bacc51a927c1850a24e7a8e176bb59",
     49852403, "77e634e6b16298862169df056b9f279dc9d4fd13f982eccc4f690c86a35e1bdd"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/zh-en/cjk_retrain_base-memory_cNY_yaJCStGwnTeXgW8A5w/exported/model.zhen.intgemm.alphas.bin.gz
    {"mt-zh.bin",
     32726806, "c430e24baad44b8e4f725458e2454aec8a760faefbd0a4592c80f114b051f692",
     43977787, "5cd149601802fc8a18124a1c1306144dbbedc058630c4ddb2d53aa76fa9c7c06"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/zh-en/cjk_retrain_base-memory_cNY_yaJCStGwnTeXgW8A5w/exported/vocab.zhen.spm.gz
    {"mt-zh.spm",
     738862, "244ac04cd4e2126852fc6f697b2aa1e04acad4492c5ec8b37453974f33f88183",
     1359697, "dff594318ab7d8b7b60b844ab98ebe6b932ae8045fab15235404c787715965b3"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/hbs-en/hbs_d85wHYN_SUmGIqekvLSNjA/exported/model.hbsen.intgemm.alphas.bin.gz
    {"mt-hbs.bin",
     22949263, "0d8d96f70543bbe38ade511f50082a4620835f31b571c0d8e7aafb59fa6232c0",
     31561787, "744c61ec0b987c44717f192fcebda7c2a1ac34f5cbfb56672771d28ff79c82c7"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/hbs-en/hbs_d85wHYN_SUmGIqekvLSNjA/exported/vocab.hbsen.spm.gz
    {"mt-hbs.spm",
     410336, "43b9a29ee78dbbd87528eac7a34d7237add158ceab6b95e6584b8c3f7e22414d",
     817335, "320561e2cef014a6d626a64822add3a387c91f609f23ea3b7f421d194075c14c"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/pl-cs-sk.tzf.gz
    {"asr-pl-cs-sk.tzf",
     31813763, "66ecf9a7b787e9dc77e8b1eb56357e38f309101ea8c531825b34961f8da891fd",
     39697123, "85fe86f3c4dd21c290d8e564def1b3c0b45c92590a39f17baf3205d16189ca84"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/cs-en/retrain_hr_EwWhUov8TP6D_oolATvbUA/exported/model.csen.intgemm.alphas.bin.gz
    {"mt-cs.bin",
     22830296, "b3a43eedf9ed1dc250ea44aaea3740c9e032a606eaae0e80ae5702f418b056f3",
     31561787, "c815273b31074492eaab0ccd78d33d7ac16f94088707ab2492abaedcb9ee0b75"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/cs-en/retrain_hr_EwWhUov8TP6D_oolATvbUA/exported/vocab.csen.spm.gz
    {"mt-cs.spm",
     412691, "6c35be6ead9eddbc2c2bda2a059c9cb91690314c15139b347d8e1f79a318f973",
     815154, "ee4b8ce15c8e1237c5f7a2d04741341beb0a5d5c09820f7ec08f13ee2b212755"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/da-en/spring-2024_U1vVpsWWT-K4L9pRfP1K1g/exported/model.daen.intgemm.alphas.bin.gz
    {"mt-da.bin",
     12525769, "483abf1ae01a79f3231f22b5c0aa44b8696fa0d5527801c7588a07ae2700836e",
     17141051, "2c1ace24220c905404bbb1de14bfeda8a391ef8d6c56f3b193a9d3e340d99b12"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/da-en/spring-2024_U1vVpsWWT-K4L9pRfP1K1g/exported/vocab.daen.spm.gz
    {"mt-da.spm",
     399344, "b0055ebdf5291b666c33f15ef41abba6820c09703fff7f6b1fc2726fa10ede73",
     796018, "b9392fcd9c53b802628d33a160f6eb52ca3d25a07ec9e015ab93b6bd5c7e8033"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/nl-en/retrain_hr_JbTCb42HREGvK8d6aOCjFQ/exported/model.nlen.intgemm.alphas.bin.gz
    {"mt-nl.bin",
     22647743, "ed02d0f965fa78335a7ef326337267c04c5c444a7261ab4cdeb82fcfbb67d617",
     31561787, "ff987741ff15a5d94fff16cbef28f2b0a85a6e9547d982fad60ac09d16d11270"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/nl-en/retrain_hr_JbTCb42HREGvK8d6aOCjFQ/exported/vocab.nlen.spm.gz
    {"mt-nl.spm",
     410222, "12c2bb8bf4d7b39cba7dc1b3eb16232ea29f1325e963eb9a29d7cc886c306599",
     807708, "c09588ca5662b230ed65bd39a07f58d9f7dd21c3a19e4aeb1bff39bf3b297c56"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/hu-fi-et.tzf.gz
    {"asr-hu-fi-et.tzf",
     37774766, "1a9748a89206e1dd0d34111d36e9c26e6ce81118da9258287601adcaaebca353",
     42240304, "0195c174615b8ebf537631b4d7e701afccb4267fbca371d0db6b58ab89790566"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/et-en/retrain_hr_RNXxp-Q9Q4GRExCoMAT77Q/exported/model.eten.intgemm.alphas.bin.gz
    {"mt-et.bin",
     22785077, "66d74dbc32b4ed8fe867fb466a7c4b8aaf7b13f66e4a8b7180b27b931fcb69b4",
     31561787, "df844b3a6df906b2e0682fb7765694f35b351854db00f964896d9c8c365fbff3"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/et-en/retrain_hr_RNXxp-Q9Q4GRExCoMAT77Q/exported/vocab.eten.spm.gz
    {"mt-et.spm",
     414262, "ae1edb16d6c7c7b9591f128038a98c4555ea3dfb9c0abfd80ee3bb4caebf8cae",
     817574, "89a3deea4ae7d674fb46a4dae39135dd4dfaac9786f2868d0b5bc5c0aca2ef83"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/fr-de.tzf.gz
    {"asr-fr-de.tzf",
     32274593, "bad824503ae2250abab9004e36e863746e540209e01200a2294314e185a6b226",
     37013290, "18d414e8063fc51930fde88790432d1072043f8a23962c494371471d3cdbb4dc"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fr-en/retrain_hr_EFgIftH_RrCyzl5gjemVNg/exported/model.fren.intgemm.alphas.bin.gz
    {"mt-fr.bin",
     23175075, "06b1eeedd3944260d00a393d12ec7192490c5b7c930b97212faf4d5f5c90a2ee",
     31561787, "15f997bc0d13808b0b0fbd0786e684a3c8a52adcd8071844b76123fdacbf2b90"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fr-en/retrain_hr_EFgIftH_RrCyzl5gjemVNg/exported/vocab.fren.spm.gz
    {"mt-fr.spm",
     409706, "8d15b219ffd32327b4cabf0d94a05a4fecb8923a4f386badbcbe5e86ede453a7",
     814404, "783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/de-en/retrain_hr2_WZOW24i4QJmIib61LeHfwg/exported/model.deen.intgemm.alphas.bin.gz
    {"mt-de.bin",
     22403755, "38b245bcfc23f6d61fd98a187436ea1320a38f41896df411b103df3e83f51681",
     31561787, "3e6f7c2c2425d10824797270b382bee718ff34af2cab9308841c82ca46dc6f20"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/de-en/retrain_hr2_WZOW24i4QJmIib61LeHfwg/exported/vocab.deen.spm.gz
    {"mt-de.spm",
     413879, "88dcd7fdbf20dc60837ce837244d0d55b20f7079f2cbd2ba8e63530632028310",
     810073, "69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/el.tzf.gz
    {"asr-el.tzf",
     35845004, "d3f8672c1908d2bcc34c92ee33b32ea89deea0c0e94559b923d5b4a7f3cc2361",
     40113843, "1812d4438bf59356ffc03658f2a6889b59a7dec00269f3735a0c7465e55c5c6a"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/el-en/spring-2024_RJucgx7LRMKB9E4oSSzdtA/exported/model.elen.intgemm.alphas.bin.gz
    {"mt-el.bin",
     12696541, "3a1d8af5cdf9ab4ace92dc988f496eb5d4e5c905834aa254b688c95a0fd5863f",
     17141051, "0a43c3716156061494d995d0c88113e789f8d919e0c88a15bc1ad360e0482a8c"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/el-en/spring-2024_RJucgx7LRMKB9E4oSSzdtA/exported/vocab.elen.spm.gz
    {"mt-el.spm",
     419174, "076f2f01f855b08870083c569bd264d22e5bee3c35d30a1d16f7c42ae0bfc50f",
     894960, "e1a1298cc2cf3968f3d7cc3b36bc463a4e1bf154272e8fb2f15142b54edc4349"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/he.tzf.gz
    {"asr-he.tzf",
     37799563, "dcda824d137c690816796803af6dfccaab82beb3a1d9387e446803b12aa2d365",
     42249722, "5e31c234cc34fa53237b0064ddf077f2d82379948b7897390817b63c9e6e02bf"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/he-en/h1-2025_IZKPrf3xQaKu56F3zmH0cw/exported/model.heen.intgemm.alphas.bin.gz
    {"mt-he.bin",
     12999905, "42b8846343a6bda677c20846622bdb9087a84ab37b0b50d90f3e6135b622505f",
     17141051, "7291cab3ec483b8cf524da96201fe947dca8c550132be21a06badeb946b5c079"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/he-en/h1-2025_IZKPrf3xQaKu56F3zmH0cw/exported/vocab.heen.spm.gz
    {"mt-he.spm",
     411769, "780458822f46ab6471bd531223fa87ebd408140f16f3d6d6e3136c0b410bd316",
     845177, "45f5d413b9208c5f24340ab0e20a63604a572784d289baa2d788deea946f79a2"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/hi-mr-ur.tzf.gz
    {"asr-hi-mr-ur.tzf",
     31845582, "e3e961db0dfb0fc7508b70015280a1e7aae97d5a458840ca08b7d475e59a94ed",
     42916681, "8b936c34c4aa1857425c016e5e304db87419129d3509835fd539ade5ddd4a133"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/hi-en/h1-2025_IcUQD-GbSJWB6WV08oDoEw/exported/model.hien.intgemm.alphas.bin.gz
    {"mt-hi.bin",
     12752013, "d30d257188bec64fceeb37483a6be8c54f1246583ad4e4f99dda174b630afeb3",
     17141051, "c82fd6ed3794b79fb9dde0718a22324502a408a9eca73497b5d0a4b8024ec6de"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/hi-en/h1-2025_IcUQD-GbSJWB6WV08oDoEw/exported/vocab.hien.spm.gz
    {"mt-hi.spm",
     430096, "7554161ff543abf09200b4feec83328259b0acb0e58003d834ad43bac47f6124",
     925436, "9cbc02094ac2ebd75211b3bb6789a9d6fa112ce3c08e897f1645f18b21fbab00"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/hu-en/next26_ehk9UNnTTNCsQ0eZhWcNXg/exported/model.huen.intgemm.alphas.bin.gz
    {"mt-hu.bin",
     22582446, "d864f7fbac38f7c0e3d9472d5a66776130440f7505126dcbe2238b9ffe897e8f",
     31561787, "477d9ff69eaaf692e9c87b5bad681748f56da2f81b0dd393665c90f5d6f7d55e"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/hu-en/next26_ehk9UNnTTNCsQ0eZhWcNXg/exported/vocab.huen.spm.gz
    {"mt-hu.spm",
     421716, "60fee5e35a452369e2920f6e2377d0da59df673945137af90040bfd46b3d5f6a",
     832895, "77f61965a24b93eef9805d32049791b05fdc351ec4b3dfb938995f947390149c"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/id-ms.tzf.gz
    {"asr-id-ms.tzf",
     31307736, "5f4dc3a9a59b4ffbac3dfcef3cbd487c1859cb3967f38c1400e7a85230ae7eac",
     37020915, "6cf71c6dff66da4e56b82cba4aa1b2042674cd3da3ba599e84e9fdf9b3533b3b"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/id-en/spring-2024_Yl0wXq-iQE6G9PpA3AQfcg/exported/model.iden.intgemm.alphas.bin.gz
    {"mt-id.bin",
     13010657, "625c237e7d1cdc12b0d9e2e666c0d3b674e13d50461268467aaa0b78c2cc5d93",
     17141051, "eeed3d8c2c78ec7011b31b2419e1d2dfdf2a7cc0ee0dbb1fcd164c934cb5d328"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/id-en/spring-2024_Yl0wXq-iQE6G9PpA3AQfcg/exported/vocab.iden.spm.gz
    {"mt-id.spm",
     379859, "74daf618f0c78d508fda867f30983e9e5679a4e21c4cd42f5dcd5e501448f48e",
     772941, "a2dd1462abd17cccbbf3fefc562131f06b293f8ff6a5efad73ebb0176810d835"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/en-es-it-pt.tzf.gz
    {"asr-en-es-it-pt.tzf",
     32201841, "7f2dcfcf16abd076769291aff538afa48ae08697c1ec69b90c7b9896f28b2e20",
     36923569, "93d31b5893148bc52012611ad0075fd84d1b51eee5b32bac8fca39fa1c8afdf3"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/it-en/retrain_hr_d1nPDwVeSD6t-HdtWA4xNg/exported/model.iten.intgemm.alphas.bin.gz
    {"mt-it.bin",
     23301774, "0bc7221c2730723ac4477e8aa1d1d5bd0b9c3450cb8d006a6f86fe5da9129c27",
     31561787, "21b70978ce2f3b4da7a06b5de86a09abe3acd30b9eee1b2ebb3582b9bad790bf"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/it-en/retrain_hr_d1nPDwVeSD6t-HdtWA4xNg/exported/vocab.iten.spm.gz
    {"mt-it.spm",
     407598, "df05fae498f519a828eb388cd08ec1b7205a8bcaf2405a5feb9f5e30c49a0977",
     812724, "3ef0211d4ae6db21440892f180f2019fe2bfc110a330ffa9d2eca9665e4f2bc5"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/ja.tzf.gz
    {"asr-ja.tzf",
     38764152, "a45ae9ceefd835f445129186d305162ee40a2c7603b2c8bd762e4a51cbb303d7",
     43302166, "a26b9d0a81371d26fd8bb53feff6488051496d9843da86a74f5838dc560b6da8"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ja-en/cjk_retrain_base-memory_NLRJLD_pQFyrvgKtbie2nA/exported/model.jaen.intgemm.alphas.bin.gz
    {"mt-ja.bin",
     32577435, "ae56ffbb5556d8e4240b2f208a7c7a2449a4b627ac9d673981ed29eaadaab79d",
     43977787, "3a603e20bfe1be86071913f9e23ab5129075bc0a8490151020ac4821e4f17302"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ja-en/cjk_retrain_base-memory_NLRJLD_pQFyrvgKtbie2nA/exported/vocab.jaen.spm.gz
    {"mt-ja.spm",
     746616, "12d693f5055525d5cc1e133c8c1b8ed787c77b9bb797400d9a14382ac69c1236",
     1443222, "5cb217758bae05877bb3f0c2f612e4e7c1e4cb03c10db11f4a47098d7ae62919"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/ko.tzf.gz
    {"asr-ko.tzf",
     37771646, "90628502ceb88b0d06f7d47a0d01f2a2c5be7ff5df940050c8a58837396a24f0",
     42241406, "e35c44fd5da9f41daed7a7a2f18ef5cf3c00946a828de698258a28dce367dc4b"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ko-en/cjk_retrain_base-memory_QgYNtG3BTzKBFSV1wl06Pg/exported/model.koen.intgemm.alphas.bin.gz
    {"mt-ko.bin",
     32152814, "1fa9af76c6a954fce14243d698c02edea38b74b1f3d149ca6a4d7f8f88ba1b92",
     43977787, "7cb30cbc0a86e242084756445268a2346136771c92b884d9b4ebb077f67d5507"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ko-en/cjk_retrain_base-memory_QgYNtG3BTzKBFSV1wl06Pg/exported/vocab.koen.spm.gz
    {"mt-ko.spm",
     706864, "3b17fba7f58bde82f4ebd7ea0f51fa96fc22c8c5c20a4e905e0498f6da0ca46c",
     1410063, "1c72b740ab793cdc3a8f16913dd6b4e806c77421077dd2d85edeb7be38418598"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/lt-lv.tzf.gz
    {"asr-lt-lv.tzf",
     36807639, "908d833e27a77289c20ff114b9567e45836d33eb7b79af037df649906b7d6991",
     41175992, "6b9cd898258b9e7eef85879e0b41a2af56e91ca6975aa5a570ef3e5f3b388148"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/lv-en/spring-2024_fkUrjGNcQiWrTQ5BcYbkgg/exported/model.lven.intgemm.alphas.bin.gz
    {"mt-lv.bin",
     12689153, "81d5f3b41f22c1759ce1398769e7732d8eb59b6056d6c46ad915e6ace05c6e01",
     17141051, "7a96dd363ae9b4485aa254ddbff042223a565a20bfe5ba0ba29b94d8ded0406a"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/lv-en/spring-2024_fkUrjGNcQiWrTQ5BcYbkgg/exported/vocab.lven.spm.gz
    {"mt-lv.spm",
     407237, "8d4e565e5f39f6e0d5033c4b2fdfc5c1e85a5857f28859765f98ced0366a4a8d",
     815278, "585a265757c071f5694d1bb7e65b73f38b1d065a62cda61510fa6c54fb87d2c9"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/lt-en/spring-2024_aAroslw9Ru-c5cam6SvLBg/exported/model.lten.intgemm.alphas.bin.gz
    {"mt-lt.bin",
     12571257, "88fa4bb09798d0f52d67f4f45a8540fdd4727bc1481cedc153dec4dc70ab892b",
     17141051, "0aa4571ede6f68db2f14d2662875b4d2e6323aeccd75e3b4377ab9072a22db70"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/lt-en/spring-2024_aAroslw9Ru-c5cam6SvLBg/exported/vocab.lten.spm.gz
    {"mt-lt.spm",
     403960, "3be489b994ec61caa9ab9a0bd5cd6d5253daacf45f0cf7dcbc2bb56a8c25391c",
     807623, "df3c6b7e9aa74ab4cce9f4ec73a44aac80be05fcd41ae55198a92c07c5ee3109"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/no-en/h1-2025_YKogHXi6Q4es3P7fEWEaBw/exported/model.noen.intgemm.alphas.bin.gz
    {"mt-no.bin",
     13193689, "61d94f5f3a514f6b54fa488f0de97ca8edea40509eab8bbfd3f25ba565353874",
     17141051, "00ab7b969156f6c948be59dad4755e47a24eeb31aa39f02f1de7bce43081cc2a"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/no-en/h1-2025_YKogHXi6Q4es3P7fEWEaBw/exported/vocab.noen.spm.gz
    {"mt-no.spm",
     409135, "0801a124577a9f303084ac70c25513bbecf9e478d81493b97c0a8186a769e196",
     802367, "23eb1743070efac5a447f4f72aafda69b1985af272cece85a2f0bb08e6fcdeef"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/fa.tzf.gz
    {"asr-fa.tzf",
     35815690, "88dce8f9af55e337f325834222808017fe5764a35e5a8ac52375b4779808e71f",
     40114515, "a80a02ad9ebf8d07b44ab748f7117a76406dab060b4db24d919095e4aab18d8e"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fa-en/h1-2025_dyvKzoMQToKWHx7bbP-TtQ/exported/model.faen.intgemm.alphas.bin.gz
    {"mt-fa.bin",
     13071390, "b72e5c310d36cc5f92f143f44bd3d5ce645c1ba71668ec016f4a947e39880a2b",
     17141051, "aa326306c177e11129de5bfeba518abc499c0b6005492766748a9c9ea6f4c712"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/fa-en/h1-2025_dyvKzoMQToKWHx7bbP-TtQ/exported/vocab.faen.spm.gz
    {"mt-fa.spm",
     416123, "23252b82bf5299f6e26925b0e40f0f3bf35d51c954e5d4402cc4072c62db6c24",
     843153, "bf36943053883d6c0fc98c2985f676a0a37042e796bad0e3df0a813d9d5393f4"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pl-en/retrain_hr_HLLa6ZwsSomB0kyBr7Iz6w/exported/model.plen.intgemm.alphas.bin.gz
    {"mt-pl.bin",
     22630393, "7f37aa5e065581c02fbd5fd4f3862a714944e223055edafe23095a68f3a49a76",
     31561787, "06dbab3baa3bbceab746bc6a3bba807878f38536382c03acddf59d3edf3b5d94"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pl-en/retrain_hr_HLLa6ZwsSomB0kyBr7Iz6w/exported/vocab.plen.spm.gz
    {"mt-pl.spm",
     413194, "90f3d5a707eb8b221ab4139de6146e4741ab3196fbadf4562b03d727a0f8b822",
     821612, "2000f182efa8ce5f69bc3f9e574666b5bc2c0af684eedd32f69d15aa9021ea85"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pt-en/retrain_hr_drxrs5bGSsOWvfK9lyZISw/exported/model.pten.intgemm.alphas.bin.gz
    {"mt-pt.bin",
     22700409, "f2d2bb46d452cef561d35504bd198fa6c6ffc47187ee987406a2ac05d9c3935f",
     31561787, "7b854f1ec5a485dd33efd7c1bc01dd7d5a57f566957c5e47722af333f0ce9157"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/pt-en/retrain_hr_drxrs5bGSsOWvfK9lyZISw/exported/vocab.pten.spm.gz
    {"mt-pt.spm",
     408686, "28c9eb4fb13f8eb661f6bb098560a1bf368d25ff890275028ea9d4f3f97b0416",
     816726, "d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/ro-sq.tzf.gz
    {"asr-ro-sq.tzf",
     36809390, "3ded1e7a2330cf38ebabbf1521d90f91ab6f3c32fbf01be009910fc190546d91",
     41175750, "4e87e1938a0ec5c6e709c9e8188cb206e70c85abaa02097ce4ea2d7e6da335bf"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ro-en/spring-2024_RwH0W_MDRK2BmZA6VzAmBg/exported/model.roen.intgemm.alphas.bin.gz
    {"mt-ro.bin",
     12722200, "217b5a3bf0aed1a2c9c47259159a4ec09fa673bf10049d23fe15902147e66785",
     17141051, "e7542557fc6dbafacddae7b48e67fcdb07bd67b3fb55a76139edf366eca5dbdb"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ro-en/spring-2024_RwH0W_MDRK2BmZA6VzAmBg/exported/vocab.roen.spm.gz
    {"mt-ro.spm",
     396717, "0f7ce73533f0c8549d8498c67e2db7502654a462ed81de687ba666dc4cf64706",
     800832, "2a690fbcd1b79bc9b99c43d582252720e0900245c82ecc813c8eb05cf063fd0c"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/en-ru-uk.tzf.gz
    {"asr-en-ru-uk.tzf",
     33400935, "5215d4e6c90b9c119f1267862d83833ba5b6ea9c28c5df4ebefe4265e26f2f53",
     38257705, "78ab8bfdf294829dcc804ec9403283bb9ce4e69483ea59812c49ea5934b7ee69"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ru-en/next26_RSpwfHrcSUC_rKTnhOEXzw/exported/model.ruen.intgemm.alphas.bin.gz
    {"mt-ru.bin",
     22805722, "1dc70ffc7dce84d46ad13b8c1908c46f0dfbf4e2ed1daaffb8b8b04315e00aa3",
     31561787, "aa0efa194b3dbd2da129ba0b8db8ef139126cb0914e57072f62061294746f1e2"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/ru-en/next26_RSpwfHrcSUC_rKTnhOEXzw/exported/vocab.ruen.spm.gz
    {"mt-ru.spm",
     441622, "20f7d8032b12a7c1bba99784fca60ccf1d49e782f3cad8791e8cf0c2063b334c",
     952371, "de8af5f87e231ee4016cec4bb482e6b584cb1ca34dcb624fc7b8398f25bb35df"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/sk-en/spring-2024_TD01UwWXRKacv3wnYeVKbg/exported/model.sken.intgemm.alphas.bin.gz
    {"mt-sk.bin",
     12821519, "5825c97bfc80435071da744ef05444119cac81f6bf80eeecd80098c741a04a4b",
     17141051, "1686f94838ace314719e945606a09a66dafd40847dd3fd352ad3f7a969aac62f"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/sk-en/spring-2024_TD01UwWXRKacv3wnYeVKbg/exported/vocab.sken.spm.gz
    {"mt-sk.spm",
     405122, "3954450491e4470532267c6af9ae05fc9dfc1a739c7fbea0dc0ea83cc3e1eba4",
     808082, "7d25655bd15f34d77db5d2cb96a51c7943c5528f37f83b677a09bb0ea4e4f59b"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/sl-en/h1-2025_TCeLyjkQRL2YbTXrUhTlAg/exported/model.slen.intgemm.alphas.bin.gz
    {"mt-sl.bin",
     23730414, "ea4929781045086ea37e689fda03dfb75e77e5abaa10a43ae0f8ea252c248040",
     31561787, "9d15df58b60048366de4f7b6e727157ffdaea3a0fd1c1759ce232b057e2f991c"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/sl-en/h1-2025_TCeLyjkQRL2YbTXrUhTlAg/exported/vocab.slen.spm.gz
    {"mt-sl.spm",
     398535, "2887bddbbd49efc3a26b1e787cb3fe2d343db05ec9f209413bd735e505144105",
     803078, "54ed331d3435e2bdc5b02462180197b77631f466fc0e61897b5469449857dd2b"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/es-en/retrain_hr_HbNjJ60BTwmVTbhfFxuduA/exported/model.esen.intgemm.alphas.bin.gz
    {"mt-es.bin",
     23288494, "54247f1e057180bca1d404dfd5c12836f65bc96cef7af98e59e55acb8bd093b1",
     31561787, "4aed7734152ae0045d1a69ae49c86cfda18f53c61f90e95e1d1de1c7c7c3b033"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/es-en/retrain_hr_HbNjJ60BTwmVTbhfFxuduA/exported/vocab.esen.spm.gz
    {"mt-es.spm",
     409312, "1658b529b8858cf2e1e8cef2c4e2d69654d77b5f714ac52205864b336dfeb3ee",
     816054, "5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/sv-en/spring-2024_ObaRXwXeSW6HA_-J5_dE-g/exported/model.sven.intgemm.alphas.bin.gz
    {"mt-sv.bin",
     12847259, "5a5351596bc22c517908628924ac63bec5f81e7225c62bf6e42bb7c66cb41987",
     17141051, "92d79e2725718b84aed486473bdfcbe6bba3e7094922d4bead8a121cfa346372"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/sv-en/spring-2024_ObaRXwXeSW6HA_-J5_dE-g/exported/vocab.sven.spm.gz
    {"mt-sv.spm",
     397625, "75c1784afa8d4b94d2f6ce064fb2facc2044c3cedfc0fbe25acd85f32b06589e",
     793049, "93427195fac4125722ed778707478ef78cb77b3fdf1ed5b93bee9fd36e30a8ec"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/th-lo.tzf.gz
    {"asr-th-lo.tzf",
     36804870, "0293cfe94a3a344c308365e348570427d6436f7bcc737da961d69eedc4c2b7d8",
     41183271, "2d80ed75a6ac3e7e7bf7a584f8ec3c879e82f100e5d0a5559147623e1764a42e"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/th-en/new-opuscleaner-en-th_aIiNAAZbRny4ODcYGOMlEA/exported/model.then.intgemm.alphas.bin.gz
    {"mt-th.bin",
     22974117, "16b0406382e6f0f2602fea63c517519173b647ea93fb130dcfe221f94cbc3126",
     31561787, "f70a501324743668b031bee19cd001a66839e8e5dfc0b4a1c44d5ea99d4e8d66"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/th-en/new-opuscleaner-en-th_aIiNAAZbRny4ODcYGOMlEA/exported/vocab.then.spm.gz
    {"mt-th.spm",
     451231, "75744883f180dbe53b5298e1b7bc3b24083ce1a3dfa54911306347f96bb897c6",
     995429, "b625d3dcdfa2b4bbec496c9a0a30d169c917464ac5ea75506c0699972fea95f0"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/tr-az.tzf.gz
    {"asr-tr-az.tzf",
     31313496, "8c24de3262e4615cb0734a32be7ebf9e48eaddf60d9a9bfd4f95d16bb0691a78",
     37020527, "7026d94521e77c9a85daa14a24a5b255cb27fce9455de2bb4d1c92a3ff2cd3e6"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/tr-en/statmt_xxxxxxxxRxSxxxxxxxxxxA/exported/model.tren.intgemm.alphas.bin.gz
    {"mt-tr.bin",
     12362908, "0939c2d12325a2f80a92d3c3ddaf718510837d03ee59303aa963b179368ec68a",
     17140836, "bd18594ac5a7f1d9997e7ea5bd80272082219cf8b1ce604766e4f207eb86abbf"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/tr-en/statmt_xxxxxxxxRxSxxxxxxxxxxA/exported/vocab.tren.spm.gz
    {"mt-tr.spm",
     409060, "dfa22c3d15a6bdfb7765edc9e42c77daff8597a9ebe088fe886094ff0baeaef1",
     811353, "ed328e589a3ccd70fd3ce7773fc3c01d8b7b18c687464cacf17fd40a8c0daadd"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/uk-en/spring-2024_WEPBsc-zQWSDn34b5KFscw/exported/model.uken.intgemm.alphas.bin.gz
    {"mt-uk.bin",
     12677432, "7cbdd1d664b22e757320ba47f79c7f658d3a581383e1f73868fce83b3fcad3d1",
     17141051, "2e7b8bc9d2569d8b4ae244e964cdc343a0aa3735cc83ecb664be84a37cb45f48"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/uk-en/spring-2024_WEPBsc-zQWSDn34b5KFscw/exported/vocab.uken.spm.gz
    {"mt-uk.spm",
     415266, "7dbbba94effd24a118ade251686c0cea991217c29123362b36f56ea5f2de6362",
     886410, "8b51480dfc4ca2d7a08d2bfdaa9e57353ca97e6cf3d5f9aba4c0179d3665bfc0"},
    // https://huggingface.co/TelegramMessenger/TinyASR/resolve/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239/models/vi.tzf.gz
    {"asr-vi.tzf",
     36794068, "57435cb0ccc03aabd571b15fe550dcb5474f7abc75d4e7f541aaa7d5cf6d25fe",
     41179177, "6c4f2ad58ad6444bae8c636c98d0ed6ef8305f266bac5769d948dcb366ade31f"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/vi-en/spring-2024_Nc0SHbrgQaiFt4_FmKBXOA/exported/model.vien.intgemm.alphas.bin.gz
    {"mt-vi.bin",
     12914609, "30239a051e58cbc0f8e256b46b9234a2a59b714bb09c091897f92786942e9861",
     17141051, "de4bf2b9ffb4d910e32720ec3a43655fb6f4062ce5219332f824fc1bdca7a5f4"},
    // https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/models/vi-en/spring-2024_Nc0SHbrgQaiFt4_FmKBXOA/exported/vocab.vien.spm.gz
    {"mt-vi.spm",
     375643, "cb532c07aeeb22e22f1319b0cff91659e7e8a8bbfd67b18f1eb513d277368474",
     757250, "cb152765d1e71ea3cf96fdb339c764b7201be7b9ab32e20cfebcf16a20fc0939"},
};

constexpr Language kLanguages[] = {
    {"af", "Afrikaans", {"asr-nl-sv-no-da-is-af.tzf", "mt-af.bin", "mt-af.spm", nullptr}},
    {"ar", "Arabic", {"asr-ar.tzf", "mt-ar.bin", "mt-ar.spm", nullptr}},
    {"bg", "Bulgarian", {"asr-bg-sr-hr-bs-sl-mk.tzf", "mt-bg.bin", "mt-bg.spm", nullptr}},
    {"zh", "Chinese", {"asr-zh.tzf", "mt-zh.bin", "mt-zh.spm", nullptr}},
    {"hr", "Croatian", {"asr-bg-sr-hr-bs-sl-mk.tzf", "mt-hbs.bin", "mt-hbs.spm", nullptr}},
    {"cs", "Czech", {"asr-pl-cs-sk.tzf", "mt-cs.bin", "mt-cs.spm", nullptr}},
    {"da", "Danish", {"asr-nl-sv-no-da-is-af.tzf", "mt-da.bin", "mt-da.spm", nullptr}},
    {"nl", "Dutch", {"asr-nl-sv-no-da-is-af.tzf", "mt-nl.bin", "mt-nl.spm", nullptr}},
    {"et", "Estonian", {"asr-hu-fi-et.tzf", "mt-et.bin", "mt-et.spm", nullptr}},
    {"fr", "French", {"asr-fr-de.tzf", "mt-fr.bin", "mt-fr.spm", nullptr}},
    {"de", "German", {"asr-fr-de.tzf", "mt-de.bin", "mt-de.spm", nullptr}},
    {"el", "Greek", {"asr-el.tzf", "mt-el.bin", "mt-el.spm", nullptr}},
    {"he", "Hebrew", {"asr-he.tzf", "mt-he.bin", "mt-he.spm", nullptr}},
    {"hi", "Hindi", {"asr-hi-mr-ur.tzf", "mt-hi.bin", "mt-hi.spm", nullptr}},
    {"hu", "Hungarian", {"asr-hu-fi-et.tzf", "mt-hu.bin", "mt-hu.spm", nullptr}},
    {"id", "Indonesian", {"asr-id-ms.tzf", "mt-id.bin", "mt-id.spm", nullptr}},
    {"it", "Italian", {"asr-en-es-it-pt.tzf", "mt-it.bin", "mt-it.spm", nullptr}},
    {"ja", "Japanese", {"asr-ja.tzf", "mt-ja.bin", "mt-ja.spm", nullptr}},
    {"ko", "Korean", {"asr-ko.tzf", "mt-ko.bin", "mt-ko.spm", nullptr}},
    {"lv", "Latvian", {"asr-lt-lv.tzf", "mt-lv.bin", "mt-lv.spm", nullptr}},
    {"lt", "Lithuanian", {"asr-lt-lv.tzf", "mt-lt.bin", "mt-lt.spm", nullptr}},
    {"no", "Norwegian", {"asr-nl-sv-no-da-is-af.tzf", "mt-no.bin", "mt-no.spm", nullptr}},
    {"fa", "Persian", {"asr-fa.tzf", "mt-fa.bin", "mt-fa.spm", nullptr}},
    {"pl", "Polish", {"asr-pl-cs-sk.tzf", "mt-pl.bin", "mt-pl.spm", nullptr}},
    {"pt", "Portuguese", {"asr-en-es-it-pt.tzf", "mt-pt.bin", "mt-pt.spm", nullptr}},
    {"ro", "Romanian", {"asr-ro-sq.tzf", "mt-ro.bin", "mt-ro.spm", nullptr}},
    {"ru", "Russian", {"asr-en-ru-uk.tzf", "mt-ru.bin", "mt-ru.spm", nullptr}},
    {"sr", "Serbian", {"asr-bg-sr-hr-bs-sl-mk.tzf", "mt-hbs.bin", "mt-hbs.spm", nullptr}},
    {"sk", "Slovak", {"asr-pl-cs-sk.tzf", "mt-sk.bin", "mt-sk.spm", nullptr}},
    {"sl", "Slovenian", {"asr-bg-sr-hr-bs-sl-mk.tzf", "mt-sl.bin", "mt-sl.spm", nullptr}},
    {"es", "Spanish", {"asr-en-es-it-pt.tzf", "mt-es.bin", "mt-es.spm", nullptr}},
    {"sv", "Swedish", {"asr-nl-sv-no-da-is-af.tzf", "mt-sv.bin", "mt-sv.spm", nullptr}},
    {"th", "Thai", {"asr-th-lo.tzf", "mt-th.bin", "mt-th.spm", nullptr}},
    {"tr", "Turkish", {"asr-tr-az.tzf", "mt-tr.bin", "mt-tr.spm", nullptr}},
    {"uk", "Ukrainian", {"asr-en-ru-uk.tzf", "mt-uk.bin", "mt-uk.spm", nullptr}},
    {"vi", "Vietnamese", {"asr-vi.tzf", "mt-vi.bin", "mt-vi.spm", nullptr}},
};
