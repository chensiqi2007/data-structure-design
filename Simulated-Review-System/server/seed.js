/**
 * 演示数据种子脚本
 * ---------------------------------------------------------
 * 直接调用 C 引擎建一棵"望仙谷景区评论区"风格的多叉树，
 * 覆盖 3 层嵌套、多个子节点（触发 4→8 扩容）、点赞数据。
 *
 * 运行：node seed.js            （会先清空现有数据）
 *       node seed.js --keep     （保留现有数据，仅追加）
 */

'use strict';

const path = require('path');
const { spawnSync } = require('child_process');

const ROOT_DIR = path.resolve(__dirname, '..');
const CORE_EXE = path.join(ROOT_DIR, 'core', 'comment_system.exe');
const DATA_FILE = path.join(ROOT_DIR, 'data', 'comments.json');

function call(args) {
  const r = spawnSync(CORE_EXE, args, {
    cwd: ROOT_DIR,
    env: { ...process.env, COMMENT_DATA: DATA_FILE },
    encoding: 'utf8',
    windowsHide: true,
  });
  const text = (r.stdout || '').trim();
  if (!text) {
    throw new Error(`引擎无输出：${args.join(' ')} / ${r.stderr || ''}`);
  }
  const json = JSON.parse(text);
  if (!json.ok) throw new Error(`引擎返回错误：${json.code} ${json.message}`);
  return json;
}

// 树形演示数据：{ author, content, likes, children: [...] }
const SEED = [
  {
    author: '拾光旅人',
    content: '望仙谷的夜，真的像把整座山挂上了灯笼。这一趟值了。',
    likes: 126,
    children: [
      {
        author: '阿柚不加冰',
        content: '请问几点去最合适？想拍那种蓝调的天。',
        likes: 18,
        children: [
          {
            author: '拾光旅人',
            content: '日落后二十分钟，天还没全黑、灯已经亮，就那十分钟最好看。',
            likes: 9,
            children: [
              {
                author: '阿柚不加冰',
                content: '收到！那我五点半就到谷口排队。',
                likes: 3,
              },
            ],
          },
          {
            author: '民宿小老板',
            content: '补一句，工作日人少一半，周末得提前一小时。',
            likes: 6,
          },
        ],
      },
      {
        author: '镜头里的风',
        content: '悬空民宿那一排灯带是必拍机位，广角镜头别带太长的。',
        likes: 42,
        children: [
          { author: '拾光旅人', content: '对，长焦根本框不下整片崖壁。', likes: 5 },
          { author: '路过的猫', content: '手机党表示只能靠全景模式硬拼。', likes: 11 },
        ],
      },
    ],
  },
  {
    author: '不加香菜',
    content: '玻璃栈道我腿软了三分钟，但风景真的没话说。',
    likes: 88,
    children: [
      {
        author: '恐高选手',
        content: '请问敢走吗？我连过街天桥都要扶栏杆。',
        likes: 15,
        children: [
          {
            author: '不加香菜',
            content: '中间有一段是全透明的，闭眼走完的，别往下看就行。',
            likes: 7,
            children: [{ author: '恐高选手', content: '那我可能得原路返回了……', likes: 4 }],
          },
        ],
      },
      { author: '摄影师老张', content: '栈道上逆光拍剪影很出片，记得压曝光。', likes: 21 },
    ],
  },
  {
    author: '周末去哪儿',
    content: '门票＋接驳车怎么买最划算？带老人去，不想走太多路。',
    likes: 33,
    children: [
      {
        author: '本地向导小陈',
        content: '直接网上买套票，接驳车单程 15 分钟，老人可以坐到底再慢慢逛。',
        likes: 26,
        children: [
          { author: '周末去哪儿', content: '明白了，谢谢你！', likes: 2 },
          {
            author: '带娃出行',
            content: '带推车的话接驳车能上去吗？',
            likes: 8,
            children: [{ author: '本地向导小陈', content: '可以，司机会帮忙收，折叠好就行。', likes: 5 }],
          },
        ],
      },
    ],
  },
  {
    author: '一只小土豆',
    content: '谷里的米酒和烤糍粑建议都试一下，十块钱一份，很解馋。',
    likes: 57,
    children: [
      { author: '吃货日记', content: '哪家？我不敢随便挑。', likes: 12 },
      { author: '千层饼爱好者', content: '糍粑要趁热，凉了就硬得像石头。', likes: 14 },
      { author: '夜爬选手', content: '我买了两份，爬到半山腰就吃完了。', likes: 6 },
      { author: '慢慢走', content: '米酒度数不高，喝完还能继续逛。', likes: 9 },
      { author: '一只小土豆', content: '就在戏台旁边那家，队伍最长那家就是。', likes: 10 },
    ],
  },
  {
    author: '不睡觉的鱼',
    content: '凌晨一点的望仙谷，安静得只剩水声。值夜班的朋友冲。',
    likes: 41,
    children: [
      {
        author: '夜猫子',
        content: '半夜还让进吗？门票是当天有效吧。',
        likes: 13,
        children: [
          {
            author: '不睡觉的鱼',
            content: '住谷内民宿可以，普通票晚上十点就清场了。',
            likes: 8,
            children: [{ author: '夜猫子', content: '那只能订房了，谢谢。', likes: 2 }],
          },
        ],
      },
    ],
  },
  {
    author: '山海之间',
    content: '从县城打车过去四十分钟，回程不好叫车，建议提前约。',
    likes: 62,
  },
  {
    author: '调色盘',
    content: '后期把高光压一点，灯笼的暖橙会更干净，别一路拉饱和。',
    likes: 29,
    children: [{ author: '摄影小白', content: '求个参数，我拍出来全糊成一片。', likes: 7 }],
  },
  {
    author: '半糖去冰',
    content: '人真的多，但走到最里面那一段瀑布，前面的人瞬间就散了。',
    likes: 36,
    children: [
      {
        author: '第一次来',
        content: '大概要走多久？',
        likes: 10,
        children: [{ author: '半糖去冰', content: '慢慢走四十分钟，一路都是景。', likes: 4 }],
      },
    ],
  },
];

function addRoot(author, content) {
  const r = call(['add_root', author, content]);
  return r.node.id;
}

function addReply(parentId, author, content) {
  const r = call(['reply', String(parentId), author, content]);
  return r.node.id;
}

function addLikes(id, n) {
  call(['like', String(id), String(n)]);
}

function plant(node, parentId) {
  const id = parentId === null
    ? addRoot(node.author, node.content)
    : addReply(parentId, node.author, node.content);

  for (const child of node.children || []) plant(child, id);

  if (node.likes) addLikes(id, node.likes);
  return id;
}

function main() {
  const keep = process.argv.includes('--keep');
  if (!keep) {
    call(['reset']);
    console.log('已清空原数据');
  }

  for (const root of SEED) plant(root, null);

  const stats = call(['stats']).stats;
  console.log(`种子写入完成：主评论 ${stats.rootCount} 条，总评论 ${stats.totalComments} 条，` +
    `最深 ${stats.maxLevels} 层，累计点赞 ${stats.totalLikes}`);
}

main();
