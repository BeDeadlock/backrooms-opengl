"""Build the project report as both DOCX and Markdown from one content source."""
import os
from docx import Document
from docx.shared import Pt, Cm, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.enum.table import WD_ALIGN_VERTICAL
from docx.enum.section import WD_SECTION
from docx.oxml import OxmlElement
from docx.oxml.ns import qn

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS = os.path.join(ROOT, 'screenshots')
DOCS = os.path.join(ROOT, 'docs')
DOC_IMG = os.path.join(DOCS, '.embed')
REPO = 'https://github.com/BeDeadlock/backrooms-opengl'


def prepare_embed_images():
    """Downscale to JPEG so the DOCX stays small enough to submit."""
    from PIL import Image
    os.makedirs(DOC_IMG, exist_ok=True)
    for name in os.listdir(SHOTS):
        if not name.lower().endswith('.png'):
            continue
        src = os.path.join(SHOTS, name)
        dst = os.path.join(DOC_IMG, os.path.splitext(name)[0] + '.jpg')
        if os.path.exists(dst):
            continue
        with Image.open(src) as img:
            img.convert('RGB').save(dst, 'JPEG', quality=92, subsampling=0)


# ---------------------------------------------------------------- content ----
# ('p', text)        body paragraph
# ('h1'|'h2', text)  section heading
# ('img', file, cap) figure with caption
# ('bullets', [..])  bulleted list
# ('code', [..])     monospaced command lines
# ('table', cap, header, rows, widths, aligns)

BLOCKS = [
('title', 'Backrooms Level 0：第一人称低恐后室场景'),
('subtitle', '计算机图形图像处理 · 上机作业项目说明文档'),

('h1', '1 项目概览'),
('p', '本项目是计算机图形图像处理课程的上机作业，目标是在不使用任何游戏引擎、渲染框架或模型加载库的前提下，用 C++ 与 OpenGL 搭出一个可以第一人称自由行走、每次启动都不一样的“后室”楼层。全部几何在启动时由代码生成，墙纸、地毯、天花板、灯板、安全出口牌乃至屏幕上的文字，也全部由算法在本机算出来再上传成纹理；仓库里没有一张外部图片，也没有任何外部模型或音频。'),
('p', '最终程序在 Windows 上以 1600×900 的窗口运行，使用 OpenGL 3.3 Core 上下文与 4 倍多重采样。一次典型运行的启动统计为：337 个可走格、118 段直线走廊、20 个岔口、95 盏荧光灯、7 处假门、3 处缺失的天花板，地面高度在 −2.50 m 到 +3.50 m 之间起伏，整层共约 2.46 万个三角面。'),

('h2', '1.1 构建、运行与操作'),
('p', '仓库自带 GLFW、GLAD、GLM 的源码，克隆后不需要联网下载任何依赖。在装有 Visual Studio 2022 的机器上执行下面两条命令即可完成构建：'),
('code', ['cmake -S . -B build -G "Visual Studio 17 2022" -A x64',
          'cmake --build build --config Release']),
('p', '构建脚本会把 shaders 目录复制到可执行文件旁边，因此直接运行 build\\Release\\backrooms.exe 即可。可选参数有三个：--seed 固定随机种子，用于复现同一套布局；--width 与 --height 指定窗口尺寸；--shots 进入截图模式，不显示窗口，按八个内置机位渲染图片后退出。'),
('p', '进入场景后，WASD 移动，鼠标控制视角，按住 Shift 奔跑，F12 将当前画面存成 BMP，Esc 退出。窗口标题栏每 0.35 秒刷新一次帧率与相机坐标，画面左上角与右上角另有信息层与俯视小地图。'),

('h2', '1.2 代码结构'),
('p', '全部源码约 3000 行，不含三方库。各部分职责如表1所示。'),
('table', '表1  源码组成与职责',
 ['文件', '行数', '职责'],
 [['src/Level.h / Level.cpp', '737', '迷宫与高度场生成、灯具与假门布置、碰撞体与视线查询'],
  ['src/Renderer.h / Renderer.cpp', '766', '静态几何批处理、光照与雾、光晕、HUD 与俯视小地图'],
  ['src/Textures.h / Textures.cpp', '436', '六类程序化纹理的生成与上传'],
  ['src/Font.h / Font.cpp', '77', '5×7 位图字体与文字绘制支持'],
  ['src/Camera.h / Shader.h', '231', '课程提供的第一人称相机与着色器封装'],
  ['src/main.cpp', '658', '主循环、输入、相机运动、截图模式'],
  ['shaders/*.vert 与 *.frag', '124', '六份独立着色器文件'],
  ['CMakeLists.txt', '43', '构建配置与着色器拷贝']],
 [6.2, 1.6, 8.2], ['left', 'center', 'left']),

('h2', '1.3 与硬性约束的对照'),
('p', '表2 逐条列出作业的硬性约束与本项目的实现方式，便于核对。'),
('table', '表2  作业约束与实现对照',
 ['约束', '实现方式', '对应位置'],
 [['C++ 调用 OpenGL，不使用游戏引擎、渲染框架、模型或场景加载库',
   '纯 C++17 加 OpenGL 3.3 Core，三方库只有 GLFW、GLAD、GLM，无任何渲染框架与加载器',
   'CMakeLists.txt'],
  ['顶点与片元着色器为独立文件，运行时从磁盘读取编译，不得内联为字符串',
   'shaders 目录下六个 .vert / .frag 文件，由 Shader 类在启动时读盘编译，源码中没有 GLSL 字符串',
   'src/Shader.h、shaders/'],
  ['几何全部由代码生成，禁止外部图片、模型、贴图与音频',
   '顶点数据在 Level 与 Renderer 中现场生成，六类纹理由 Textures 用周期函数、值噪声、哈希与网格算出',
   'src/Level.cpp、src/Textures.cpp'],
  ['每次启动随机生成布局',
   '未指定 --seed 时以系统时钟为种子，迷宫、坡道、灯位、假门、缺顶全部由该种子驱动',
   'src/main.cpp、src/Level.cpp'],
  ['含上下坡与平地、不少于 6 条走廊、多个转角、至少 1 个分支、空间连通',
   '完美迷宫保证全连通；单次运行 118 段直线走廊、20 个岔口、上坡 46 格、下坡 57 格、平地 234 格',
   '第 2.1 节'],
  ['不得掉出地面、穿出天花板、走进几何体内部',
   '相机与地面共用 heightAt() 插值；墙顶由共享角点高度推出；圆形碰撞体逐轴滑动，无法进入封闭格',
   'src/Level.cpp、src/main.cpp'],
  ['第一人称相机，WASD 移动',
   '课程提供的 Camera 加自定义位移积分、速度平滑与步伐起伏',
   'src/main.cpp'],
  ['须有碰撞或边界约束，不能穿墙、不能穿模',
   '半径 0.33 m 的圆对封闭格做最近点判定，位移按 0.06 m 子步、按轴分离地试位',
   'src/Level.cpp'],
  ['场景中须有雾',
   '片元着色器中的指数雾，密度 0.042，雾色为暗暖灰',
   'shaders/scene.frag'],
  ['至少 2 个与荧光灯位置对应的点光源，按距离衰减',
   '单次运行约 95 盏灯，每帧取最近 16 盏，衰减为 1/(1+0.09d+0.028d²)',
   'src/Renderer.cpp、shaders/scene.frag'],
  ['窗口或标题栏显示 FPS 与相机坐标，周期刷新',
   '标题栏每 0.35 秒刷新一次，HUD 同步显示',
   'src/main.cpp'],
  ['窗口右上角显示俯视小地图',
   '248×248 小地图，按格高与光照着色，含灯位与玩家朝向',
   'src/Renderer.cpp'],
  ['禁止突然全屏强闪、血腥或肢体、其他强恐内容',
   '灯光只做低频缓慢明暗，曲线中无阶跃；材质无红色，几何无人体',
   '第 4 节']],
 [4.4, 6.8, 4.6], ['left', 'left', 'left']),

('h1', '2 场景的搭建'),
('p', '这一节说明“场景是怎么长出来的”。顺序按生成流程走：先是平面上的迷宫，再是竖直方向上的高度，最后才是表面、光与相机。'),

('h2', '2.1 平面与高度：从迷宫到可走的坡道'),
('p', '楼层建在一张 27×27 的方格网上，每格 3 m 见方，墙高 3 m。尺寸是刻意选的：3 m 宽的走廊与 3 m 的层高接近真实办公楼，但天花板比住宅低一截，人站在里面会本能地觉得“压”。'),
('p', '生成的第一步是凿迷宫。程序从 (1,1) 出发做深度优先搜索，每次跨两格打通中间的墙，得到一座没有环、全连通的完美迷宫。27×27 的网格被切成 337 个可走格、118 段长度不一的直线走廊和 20 个岔口。完美迷宫的价值在于：不存在到不了的角落，也不会出现玩家被围死的孤立区域。'),
('p', '第二步是把平地变成坡地。对迷宫建一棵生成树，从入口开始沿树传播高度：每往下一格，地面按 0.50 m 的幅度升高或降低（3 m 一格，坡度约 17%），一段坡走 4 到 6 格后可能翻转方向；高度被夹在 −3.0 m 与 +3.6 m 之间，越界即强制反向。为了不让整层变成单向的下坡，生成时先预置一段必须上行、一段必须下行，再让深度较大的分支以 5% 的概率自发上下。'),
('p', '第三步是让地面真正连续。每个格点的高度取周围四个开放格高度的平均值，相邻格因此共享同一条边上的两个顶点，地面不会在格子交界处裂开。相机使用的高度也来自同一个 heightAt() 双线性插值函数，所以无论走到哪里，眼高都严格贴着脚下的地面——这是“不掉出地面”的结构性保证，而不是靠事后修补。'),
('p', '墙体只出现在开放格与封闭格之间。一段墙的底边取两端角点的高度，顶边在底边之上再加 3 m，于是坡道上的墙顶也跟着倾斜，玩家不会在坡底看到半截悬空的墙。踢脚线沿墙法线外推 2.5 cm，避免与墙面产生 z-fighting。'),
('p', '碰撞在每一步位移里完成：把玩家看成一个半径 0.33 m 的圆，对周围封闭格的包围盒求最近点，距离小于半径即判定碰撞；位移被拆成 0.06 m 的子步，每步先试 X 轴再试 Z 轴，某个轴撞墙就只取消那个轴的分量。这样贴着墙走会自然地滑过去，而不是被卡住或弹开。'),

('h2', '2.2 表面材质：全部由算法生成'),
('p', '六类纹理全部先在 CPU 上算好再上传，统一使用 REPEAT 寻址、mipmap 与各向异性过滤。墙面、地面与天花板为 512×512，灯板与出口牌为 256×128，字体图集为 128×48。'),
('p', '墙纸以 (0.76, 0.70, 0.50) 的暖黄为底，叠三层结构：沿 u 方向的细竖条纹，每个 3 m 单元 26 条、约 11 cm 一条，模拟压花墙纸的竖纹；值噪声分形做的纸纤维；以及在 v≈0.5 处一道横向卷纸接缝——3 m 高的墙，这道缝正好落在 1.5 m 的护墙板高度。再往上叠 fbm 湿渍：噪声超过 0.56 的区域整体压暗，越靠近地面越明显；上下边缘各压一道暗带，充当顶角与踢脚线附近的积灰。'),
('p', '地毯是 (0.33, 0.29, 0.23) 的深褐，混合哈希散点、噪声纤维与按四分之一划分的地毯砖缝（约 0.75 m 一块），再叠几块不规则的磨损与污渍。深棕在暖光下会被抬成偏红的褐，正好与墙纸的浅黄拉开层次。'),
('p', '天花板是矿棉吸音板的米白 (0.80, 0.78, 0.68)，带十字格缝与三处指数衰减的水渍。格缝把 3 m 的天花板切成 1.5 m 的板块，给抬头的人一个尺度参照。'),
('p', '同一套墙纸还有一个变体：每个单元在 u 0.28 到 0.60、v 0 到 0.70 的范围挖出一个门洞，洞内几乎全黑（亮度 0.05），顶端留一道高光，右侧画一个门把手。换算成真实尺寸，这个洞宽 0.96 m、高 2.1 m，恰好是一扇门。它只铺在一条特定的直走廊上，用于第 3.5 节的效果。'),
('p', '灯板是 256×128 的白面，叠竖向扩散棱与两端衰减，读起来像一根双管灯罩；出口牌是深绿底、亮绿描边，中间用自写的 5×7 位图字体放大六倍画出 EXIT 四个字母。'),
('p', '这套纹理没有一张来自外部素材，所以“旧”不能靠贴图自带，只能靠算法把瑕疵写进去：接缝、湿渍、纤维、砖缝、磨损。反过来，这也让画面里每一处污渍都由同一个种子决定，重跑一次不会变样。'),

('h2', '2.3 光照与雾'),
('p', '灯具按 44% 的概率撒在开放格上，并强制任意两盏至少隔一格。场景里通常有 95 盏左右，其中约 22% 是“死灯”——灯罩与外壳都在，唯独不发光。每盏活灯是一个独立的点光源，基准功率 1.35 到 1.85，各自带随机的相位与速度。'),
('p', '每帧渲染前，程序把距离 46 m 以内、且与相机之间没有墙遮挡的灯收集起来，按距离排序后只把最近的 16 盏送进着色器。片元着色器对每盏灯计算 1/(1+0.09d+0.028d²) 的衰减：10 m 处还剩约五分之一，20 m 处不足十分之一。灯板本身按 1.35 的自发光系数直接加到颜色上，再叠一层加色混合的径向光晕，于是走廊里会出现一团一团的暖色光池。'),
('p', '点光源贴在灯板下方，法线朝下的天花板本来收不到光，画面会变成“墙亮顶黑”。解法是在漫反射项里加一个全向项：每个光源的贡献写成 (ndl+0.20)×衰减×0.82，天花板再额外加 0.16，用它替代真实但昂贵的间接光。这个近似让天花板在灯下有一层柔和的过渡，而不是一块死板的灰。'),
('p', '环境光只有 (0.080, 0.075, 0.061)，并随法线朝上的程度与一个 0.17 rad/s 的慢正弦轻微呼吸。它低到几乎不改变明暗关系，只保证墙角不会完全没有信息。'),
('p', '雾是指数雾，密度 0.042，颜色 (0.095, 0.086, 0.063)——一种比墙纸暗得多的暖灰。20 m 处有 57% 的颜色被雾替换，40 m 处超过 80%。雾不只是氛围：它把可视距离压到三十米内，让走廊尽头永远是一团说不清的暖灰。'),

('h2', '2.4 相机与运动'),
('p', '视角 62°，近平面 0.05 m，远平面 250 m。眼高 1.62 m，碰撞半径 0.33 m，步行 3.2 m/s，按住 Shift 为 5.3 m/s。速度不是直接赋值，而是按 k = 1 − e 的 −11Δt 次幂平滑逼近目标速度，起步与刹车都带一点惯性。'),
('p', '相机在眼高之上还叠了两层很小的运动：走路时正弦步伐起伏，幅度 3 cm，频率随速度从 5.4 增加到约 8；站立时正弦呼吸，周期约 5.5 秒，幅度 6 mm。两者都远小于视野中物体的尺度，只作为“身体还在”的提示。'),

('h2', '2.5 信息层：标题栏、HUD 与小地图'),
('p', '标题栏每 0.35 秒刷新一次，格式如“Backrooms // Level 0 | FPS 60 | X 10.5 Y -0.88 Z 4.5”。HUD 左上角同步显示种子、帧率与坐标，右上角是 248×248 的俯视小地图：每个开放格按高度与当地光照混成暗绿到暖黄，灯位画成小点（出口灯用绿色），玩家是橙色的三角箭头。底部一行提示按键，屏幕中心一个 4 像素的准星。'),
('p', 'HUD 的文字没有使用任何字体文件，而是自写的一套 5×7 位图字体：16×6 个字符格、每格 8×8 像素，启动时把字形覆盖率写进一张 128×48 的图集，再用带 alpha 的四边形画出来。'),

('h1', '3 氛围设计与设计意图'),
('p', '这一节的每一项都对应作业中“在基本要求之外增加的低恐内容”。每一项先写它做了什么，再写为什么这样做——这份作业真正要说明的不是加了什么效果，而是这些选择想让人产生什么感觉。'),

('h2', '3.1 统一的暖黄：先建立“熟悉”'),
('img', '01_corridor_bright.png', '图1  主走廊：长直段，暖黄的墙纸与深棕地毯构成整层的主色'),
('p', '整层只有一种主色：墙纸的暖黄。它覆盖走廊两侧所有的墙，被灯一照就泛出旧纸张和旧油漆混合的颜色；地毯是深棕，天花板是米白，三者饱和度都被压到 88%，没有一种颜色跳出来。图1 是最长的一段直走廊，画面里除了地毯的棕与灯板的暖白，几乎找不到第四种颜色。'),
('p', '设计意图：恐惧要有参照物。如果一睁眼就是黑的、怪的，玩家只会紧张，不会不安。先用一层毫无攻击性的暖黄把“这是一间普通办公楼”的印象建立起来，后面所有的异常才有落差。压低的饱和度则是为了让画面像一段旧录像，而不是一张干净的渲染图。'),

('h2', '3.2 荧光灯的缓慢呼吸'),
('img', '03_junction.png', '图2  岔口：全场光照最强的一处，灯板正下方形成一片接近过曝的暖色'),
('p', '每盏灯的亮度不是常数，而是 0.90 加两个正弦：一个 1.7 倍速的主波动，幅度 10%；一个 6.3 倍速的小抖动，幅度 3.5%；再乘一个 0.11 rad/s 的慢包络，包络接近峰值时把亮度平滑压到四成半。慢包络的周期约 57 秒，也就是说一条走廊大约一分钟暗一次。图2 是全场光照最强的岔口，能看到灯板正下方那片被推高的暖色。'),
('p', '设计意图：让“照明”变成一个活的东西。人走进一间房，第一件事是确认灯是不是好的；灯一旦会自己变暗，安全感就不再由空间提供，而由这盏灯的心情提供。周期取到几十秒、幅度只有一半，是为了让它像接触不良的老灯管，而不是恐怖片里的频闪——作业明确禁止突然的全屏强闪，这条曲线在数学上也不可能产生突变。'),

('h2', '3.3 死灯与暗段：把照明变成运气'),
('img', '05_dark_stretch.png', '图3  暗段：全场光照最低的一处，最近的活灯在身后二十余米'),
('p', '约 22% 的灯是死的：灯罩、外壳、位置都在，唯独不发光。光照因此不均质，走廊被切成一段段亮区与暗区。图3 是全场最暗的一段，画面上只剩远处两个光点，近处只有踢脚线与地毯的一点反光。'),
('p', '设计意图：把“有没有光”变成一种运气。当玩家发现某一段路只能靠远处一盏灯判断前面还有没有墙时，他会开始记住灯的位置——这正是后室传说里“靠灯认路”的经验。暗段同时也是节奏：一直亮会疲劳，一直黑会麻木，明暗交替才让人持续保持注意。'),

('h2', '3.4 缺失的天花板：向上的破口'),
('img', '06_ceiling_void.png', '图4  缺顶：整格天花板被拿掉，抬头是一片没有任何反射的黑'),
('p', '生成时会在深度较大的区域挑 3 处，把整格的天花板拿掉，并保证彼此至少隔 5 格，避免连成一片。抬头能看见的是没有任何反射的黑色，边缘是天花板板材的断面。这一格里的灯会被一并删掉，否则洞口会出现一团悬空的光晕。图4 是站在洞口前两格、抬头约 30° 拍的画面。'),
('p', '设计意图：给空间一个“向上的出口”，但这个出口通往的不是天空。后室的压迫感一半来自封闭，另一半来自“封闭得不彻底”，一块缺失的天花板同时提供了这两种感觉。这里刻意不做任何东西从上面下来——低恐的原则是让想象工作，而不是替玩家把想象填满。'),

('h2', '3.5 满墙的门洞：出口的幻觉'),
('img', '04_door_wall.png', '图5  门洞走廊：两侧每隔 3 m 出现一扇尺寸完全正确的门'),
('p', '程序把所有长度不小于 3 的直线走廊收集起来排序，取第二长的一条，在它的前 8 格铺上带门洞的墙纸变体。于是一段走廊的两侧，每隔 3 m 就出现一扇尺寸完全正确的门，门里是纯黑。图5 是这条走廊的中段，两侧的门几乎以相同间距向纵深排列。'),
('p', '设计意图：门是人最熟悉的一种“可以离开”的承诺。当这个承诺以完全相同的尺寸、完全相同的间距重复八次，它就从希望变成了图案；玩家走到第三扇门时会开始怀疑这些门后面是不是什么都没有，走到第八扇时会确认：这一层根本没有门。用重复消解意义，比画一只怪物更省，也更冷。'),

('h2', '3.6 一扇打不开的门'),
('img', '07_fake_door.png', '图6  假门：深色门扇与门框贴在墙上，走近会被碰撞体挡住'),
('p', '除了墙纸上的假门洞，场景里另有 7 处真正做出来的假门：一圈深色门框，一扇 1.0×2.10 m 的门扇，贴墙立在走廊侧面。门扇比墙纸暗得多，也不反光，没有任何可以转动的把手。图6 是其中一扇的正对特写。'),
('p', '设计意图：把“可以进去”降级成“只能看”。玩家看见门会本能地朝它走，走到跟前才发现它是一块贴片——这一次小小的否定，比远远看见一个怪物更贴近后室的经验：空间在骗你，而且骗得很客气。'),

('h2', '3.7 唯一的冷色：出口'),
('img', '08_exit_sign.png', '图7  安全出口牌：全场唯一的冷色光源，牌下的墙上并没有门'),
('p', '整层只有一处冷色：一块 0.62×0.31 m 的绿色 EXIT 牌，贴在某一面墙上，亮度 0.55，自发光系数 1.6，是全场唯一不被暖黄污染的光源。图7 里牌子上方的灯板依旧亮着，绿色与暖黄在同一画面里对抗。'),
('p', '设计意图：给一点希望，但不给兑现。绿色在这里承担的是“方向”的符号，人看见它会立刻朝它走；走到跟前，牌子依旧亮着，墙依旧完整。让唯一的冷色落空，比让整层都没有出口更让人记得住。'),

('h2', '3.8 坡道与高度差：脚下不再确定'),
('img', '02_ramp_down.png', '图8  下坡：从坡顶回望，地面在十余米内下降约一米'),
('p', '地面在 −3.0 m 到 +3.6 m 之间起伏，单格坡度约 17%，一段坡通常连续四到六格，也就是走十几米就升降一米上下。图8 是从坡顶回望的一段下行坡，走廊的地平线明显向下折。'),
('p', '设计意图：办公楼不该有坡。人对水平面有非常稳定的预期，脚下一旦开始倾斜，整个空间的“楼层感”就塌了；坡道还会不断改变视线高度，让同一段墙在眼里一会儿高一会儿矮。它不需要任何特效，只用几何就完成了对常识的第一次违背。'),

('h2', '3.9 雾：把尽头交给距离'),
('p', '雾密度 0.042，颜色比墙纸暗一档。效果是：十米之内清楚，二十米开始褪色，三十米之后只剩一个方向。走廊尽头如果清清楚楚是一堵墙，空间就是有限的、可理解的；被雾吃掉之后，尽头既可能是墙，也可能是转角，还可能是没有尽头。'),
('p', '设计意图：接管“尽头”。它同时解决了两个问题——氛围上让远端不可确认，工程上省掉了远景的细节；它也让远处的灯只剩一个光点，正好配合第 3.3 节的“靠灯认路”。'),

('h2', '3.10 身体的痕迹与影像质感'),
('p', '画面最后叠了三层很轻的处理：按屏幕坐标哈希的胶片颗粒（±0.038）、按半径 2.2 次幂衰减的暗角（中心保留，边缘压到 48%）、以及八米之外逐渐混入的一点冷色 (0.86, 0.90, 0.96)。'),
('p', '设计意图：让它像“被看见”而不是“被渲染”。颗粒能盖掉大面积平墙上的色带与重复感，暗角把注意力压回走廊中轴，远场冷色给暖黄一个极轻的对抗色，让画面不至于闷成一块。三者都控制在几乎察觉不到的强度，只改变质感，不改变可读性。'),

('h1', '4 低恐的尺度控制'),
('p', '“低恐”不是“恐怖元素少一点”，而是把恐惧的来源从事件换成空间。这一版里没有任何会动的东西、没有血、没有突然出现的脸，也没有音效；全部异常都来自三件事：不合逻辑的连通（坡道与缺顶）、不可靠的光（死灯与缓慢明暗）、以及落空的承诺（假门、门洞与出口牌）。'),
('p', '密度上做了明确限制：灯 44% 一格、假门 7 处、缺顶 3 处、暗段由死灯自然形成。异常之间不能挨得太近，否则玩家会把它们当成一个“关卡”，而不是当成这层楼本来的样子。'),
('p', '节奏上，唯一会周期变化的是灯光，周期约 57 秒、幅度不超过一半，其余全部是静态的。作业禁止突然的全屏强闪、血腥与肢体，这几条在实现上是硬约束：灯光的曲线没有阶跃，材质里没有红色，几何里没有人体。'),
('p', '最后是“可退出”：雾把可视距离压到三十米，灯提供方向，HUD 与小地图提供位置，玩家任何时候都知道自己在哪、能往哪走。低恐应当让人想继续走，而不是想关掉程序。'),

('h1', '5 场景截图清单'),
('p', '以下 8 张截图取自同一次运行，种子 20261128，分辨率 1600×900，由截图模式在隐藏窗口下按固定机位渲染，覆盖主走廊、坡道、岔口、门洞壁纸、暗段、缺顶、假门与出口牌八种区域与光照条件。画面中的标题信息与 HUD 均为程序运行时的真实输出，图号与第 3 节正文一致。'),
('table', '表3  八张场景截图的区域与光照条件',
 ['图号', '文件', '所在区域', '光照条件', '相机位置'],
 [['图1', '01_corridor_bright', '最长直走廊', '明亮，连续三盏活灯', 'X 10.5  Y -0.88  Z 4.5'],
  ['图2', '03_junction', '三向岔口', '全场最亮，灯板正下方', 'X 46.5  Y -0.88  Z 16.5'],
  ['图3', '05_dark_stretch', '暗段', '全场最暗，仅远处两点灯光', 'X 4.5  Y 1.12  Z 76.5'],
  ['图4', '06_ceiling_void', '缺天花板处', '自上而下无光，洞口全黑', 'X 76.5  Y -0.78  Z 58.5'],
  ['图5', '04_door_wall', '门洞壁纸走廊', '中等，两侧灯均匀', 'X 16.5  Y 1.62  Z 10.5'],
  ['图6', '07_fake_door', '假门', '弱光，门扇几乎不反光', 'X 34.5  Y 1.62  Z 21.9'],
  ['图7', '08_exit_sign', '安全出口牌', '冷光，全场唯一绿色光源', 'X 13.5  Y 1.62  Z 10.0'],
  ['图8', '02_ramp_down', '下行坡道', '偏暗，坡底灯光被雾削弱', 'X 70.5  Y 1.62  Z 4.5']],
 [1.2, 3.6, 3.4, 4.4, 3.4], ['center', 'left', 'left', 'left', 'left']),

('h1', '6 已知限制'),
('bullets', [
 '只有一层，且所有门都不可进入；假门是贴片，门洞壁纸只是图案，没有室内空间。',
 '没有实时阴影与反射：光源贡献只用距离衰减加全向项近似，灯下没有投影，水面与金属也不存在。',
 '没有声音。作业禁止使用外部音频，程序也没有实现程序化音效。',
 '小地图固定北向上，不随视角旋转；只画格子与灯位，不画高度剖面。',
 '抗锯齿只有 4 倍多重采样，细长灯管的边缘在低分辨率窗口下仍会有轻微锯齿。',
 '纹理分辨率 512 见方，贴近墙面看会糊；门洞与踢脚线的接缝在极近处可见。',
 '坡道用顶点平均近似，转角处的坡度会略微变软，不如直坡利落。',
 '截图模式固定 8 个机位，不能在截图时自由取景。',
]),

('h1', '7 复现与仓库'),
('p', '源码、文档与截图均已提交到公开仓库：' + REPO + '。按第 1.1 节的两条命令构建后，执行 backrooms.exe --shots shots --seed 20261128 即可复现本文全部 8 张截图；不加 --shots 则进入可交互的第一人称模式，每次启动都会生成新的楼层。'),
('p', '文档提供 docx 与 md 两个版本，截图位于 screenshots 目录，构建产物与原始 BMP 不纳入版本库。'),
]


# ------------------------------------------------------------- docx render ---
def set_font(run, cn='宋体', en='Times New Roman', size=12, bold=False, color=(0, 0, 0)):
    run.font.name = en
    run.font.size = Pt(size)
    run.font.bold = bold
    run.font.color.rgb = RGBColor(*color)
    rpr = run._element.get_or_add_rPr()
    fonts = rpr.find(qn('w:rFonts'))
    if fonts is None:
        fonts = OxmlElement('w:rFonts')
        rpr.append(fonts)
    fonts.set(qn('w:ascii'), en)
    fonts.set(qn('w:hAnsi'), en)
    fonts.set(qn('w:eastAsia'), cn)


def shade_par(p, fill):
    ppr = p._element.get_or_add_pPr()
    shd = OxmlElement('w:shd')
    shd.set(qn('w:val'), 'clear')
    shd.set(qn('w:color'), 'auto')
    shd.set(qn('w:fill'), fill)
    ppr.append(shd)


def add_body(doc, text):
    p = doc.add_paragraph()
    pf = p.paragraph_format
    pf.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    pf.line_spacing = 1.5
    pf.space_before = Pt(0)
    pf.space_after = Pt(0)
    ppr = p._element.get_or_add_pPr()
    ind = OxmlElement('w:ind')
    ind.set(qn('w:firstLineChars'), '200')
    ind.set(qn('w:firstLine'), '480')
    ppr.append(ind)
    run = p.add_run(text)
    set_font(run)
    return p


def add_heading(doc, text, level):
    p = doc.add_paragraph(style='Heading %d' % level)
    pf = p.paragraph_format
    pf.keep_with_next = True
    if level == 1:
        pf.space_before = Pt(14)
        pf.space_after = Pt(6)
        size = 16
    else:
        pf.space_before = Pt(11)
        pf.space_after = Pt(5)
        size = 14
    pf.first_line_indent = Pt(0)
    run = p.add_run(text)
    set_font(run, cn='黑体', size=size, bold=True)
    return p


def add_caption(doc, text, before=4, after=18):
    p = doc.add_paragraph()
    pf = p.paragraph_format
    pf.alignment = WD_ALIGN_PARAGRAPH.CENTER
    pf.space_before = Pt(before)
    pf.space_after = Pt(after)
    pf.line_spacing = 1.0
    pf.first_line_indent = Pt(0)
    run = p.add_run(text)
    set_font(run, size=10.5)
    return p


def add_image(doc, filename, caption):
    p = doc.add_paragraph()
    pf = p.paragraph_format
    pf.alignment = WD_ALIGN_PARAGRAPH.CENTER
    pf.space_before = Pt(6)
    pf.space_after = Pt(0)
    pf.keep_with_next = True
    pf.first_line_indent = Pt(0)
    pf.line_spacing = 1.0
    run = p.add_run()
    embed = os.path.splitext(filename)[0] + '.jpg'
    run.add_picture(os.path.join(DOC_IMG, embed), width=Cm(15.4))
    add_caption(doc, caption)


def add_code(doc, lines):
    for line in lines:
        p = doc.add_paragraph()
        pf = p.paragraph_format
        pf.alignment = WD_ALIGN_PARAGRAPH.LEFT
        pf.line_spacing = 1.0
        pf.space_before = Pt(0)
        pf.space_after = Pt(0)
        pf.left_indent = Cm(0.6)
        pf.first_line_indent = Pt(0)
        shade_par(p, 'F2F2F2')
        run = p.add_run(line)
        set_font(run, cn='宋体', en='Consolas', size=10.5)
    doc.add_paragraph().paragraph_format.space_after = Pt(0)


def add_bullets(doc, items):
    for item in items:
        p = doc.add_paragraph(style='List Bullet')
        pf = p.paragraph_format
        pf.line_spacing = 1.5
        pf.space_before = Pt(0)
        pf.space_after = Pt(0)
        pf.first_line_indent = Pt(0)
        run = p.add_run(item)
        set_font(run)


def set_cell_margins(table, left=108, right=108, top=0, bottom=0):
    tblpr = table._tbl.tblPr
    mar = OxmlElement('w:tblCellMar')
    for side, val in (('top', top), ('left', left), ('bottom', bottom), ('right', right)):
        node = OxmlElement('w:' + side)
        node.set(qn('w:w'), str(val))
        node.set(qn('w:type'), 'dxa')
        mar.append(node)
    tblpr.append(mar)


def set_table_borders(table, sz=4):
    tblpr = table._tbl.tblPr
    borders = OxmlElement('w:tblBorders')
    for edge in ('top', 'left', 'bottom', 'right', 'insideH', 'insideV'):
        node = OxmlElement('w:' + edge)
        node.set(qn('w:val'), 'single')
        node.set(qn('w:sz'), str(sz))
        node.set(qn('w:space'), '0')
        node.set(qn('w:color'), '000000')
        borders.append(node)
    tblpr.append(borders)


def add_table(doc, caption, header, rows, widths, aligns):
    add_caption(doc, caption, before=6, after=4)
    table = doc.add_table(rows=1 + len(rows), cols=len(header))
    table.autofit = False
    set_table_borders(table)
    set_cell_margins(table)
    for idx, w in enumerate(widths):
        table.columns[idx].width = Cm(w)
    # header row
    trpr = table.rows[0]._tr.get_or_add_trPr()
    head = OxmlElement('w:tblHeader')
    head.set(qn('w:val'), 'true')
    trpr.append(head)
    for cidx, text in enumerate(header):
        cell = table.rows[0].cells[cidx]
        cell.width = Cm(widths[cidx])
        cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
        p = cell.paragraphs[0]
        p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
        p.paragraph_format.line_spacing = 1.0
        p.paragraph_format.space_before = Pt(2)
        p.paragraph_format.space_after = Pt(2)
        p.paragraph_format.first_line_indent = Pt(0)
        shade_cell(cell, 'F2F2F2')
        run = p.add_run(text)
        set_font(run, size=10.5, bold=True)
    for ridx, row in enumerate(rows, start=1):
        trpr = table.rows[ridx]._tr.get_or_add_trPr()
        cant = OxmlElement('w:cantSplit')
        trpr.append(cant)
        for cidx, text in enumerate(row):
            cell = table.rows[ridx].cells[cidx]
            cell.width = Cm(widths[cidx])
            cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
            p = cell.paragraphs[0]
            p.paragraph_format.alignment = (WD_ALIGN_PARAGRAPH.CENTER
                                            if aligns[cidx] == 'center'
                                            else WD_ALIGN_PARAGRAPH.LEFT)
            p.paragraph_format.line_spacing = 1.0
            p.paragraph_format.space_before = Pt(2)
            p.paragraph_format.space_after = Pt(2)
            p.paragraph_format.first_line_indent = Pt(0)
            run = p.add_run(text)
            set_font(run, size=10.5)
    doc.add_paragraph().paragraph_format.space_after = Pt(0)


def shade_cell(cell, fill):
    tcpr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement('w:shd')
    shd.set(qn('w:val'), 'clear')
    shd.set(qn('w:color'), 'auto')
    shd.set(qn('w:fill'), fill)
    tcpr.append(shd)


def add_toc(doc):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.first_line_indent = Pt(0)
    fld = OxmlElement('w:fldSimple')
    fld.set(qn('w:instr'), 'TOC \\o "1-2" \\h \\z \\u')
    run = OxmlElement('w:r')
    rpr = OxmlElement('w:rPr')
    fonts = OxmlElement('w:rFonts')
    fonts.set(qn('w:eastAsia'), '宋体')
    fonts.set(qn('w:ascii'), 'Times New Roman')
    fonts.set(qn('w:hAnsi'), 'Times New Roman')
    rpr.append(fonts)
    sz = OxmlElement('w:sz')
    sz.set(qn('w:val'), '24')
    rpr.append(sz)
    run.append(rpr)
    t = OxmlElement('w:t')
    t.text = '目录：在 Word 中按 F9 或右键“更新域”即可生成'
    run.append(t)
    fld.append(run)
    p._p.append(fld)


def set_page_start(section, start=1):
    sectpr = section._sectPr
    pg = sectpr.find(qn('w:pgNumType'))
    if pg is None:
        pg = OxmlElement('w:pgNumType')
        cols = sectpr.find(qn('w:cols'))
        if cols is not None:
            cols.addprevious(pg)
        else:
            sectpr.append(pg)
    pg.set(qn('w:start'), str(start))


def add_page_number(footer):
    p = footer.paragraphs[0]
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run()
    set_font(run, size=10.5)
    fld_begin = OxmlElement('w:fldChar')
    fld_begin.set(qn('w:fldCharType'), 'begin')
    instr = OxmlElement('w:instrText')
    instr.set(qn('xml:space'), 'preserve')
    instr.text = ' PAGE '
    fld_sep = OxmlElement('w:fldChar')
    fld_sep.set(qn('w:fldCharType'), 'separate')
    num = OxmlElement('w:t')
    num.text = '1'
    fld_end = OxmlElement('w:fldChar')
    fld_end.set(qn('w:fldCharType'), 'end')
    for node in (fld_begin, instr, fld_sep, num, fld_end):
        run._r.append(node)


def build_docx(path):
    doc = Document()
    section = doc.sections[0]
    section.page_width = Cm(21)
    section.page_height = Cm(29.7)
    section.left_margin = Cm(2.5)
    section.right_margin = Cm(2.5)
    section.top_margin = Cm(2.5)
    section.bottom_margin = Cm(2.5)

    normal = doc.styles['Normal']
    normal.font.name = 'Times New Roman'
    normal.font.size = Pt(12)
    normal.element.rPr.rFonts.set(qn('w:eastAsia'), '宋体')

    # update fields on open so the TOC fills itself
    settings = doc.settings.element
    uf = OxmlElement('w:updateFields')
    uf.set(qn('w:val'), 'true')
    settings.append(uf)

    # ---- title page
    for block in BLOCKS[:2]:
        kind = block[0]
        if kind == 'title':
            p = doc.add_paragraph(style='Title')
            pf = p.paragraph_format
            pf.alignment = WD_ALIGN_PARAGRAPH.CENTER
            pf.space_before = Pt(120)
            pf.space_after = Pt(18)
            pf.line_spacing = 1.0
            pf.first_line_indent = Pt(0)
            run = p.add_run(block[1])
            set_font(run, cn='黑体', size=18, bold=True)
        elif kind == 'subtitle':
            p = doc.add_paragraph(style='Subtitle')
            pf = p.paragraph_format
            pf.alignment = WD_ALIGN_PARAGRAPH.CENTER
            pf.space_before = Pt(0)
            pf.space_after = Pt(12)
            pf.line_spacing = 1.0
            pf.first_line_indent = Pt(0)
            run = p.add_run(block[1])
            set_font(run, cn='楷体', size=12)
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(260)
    p.paragraph_format.first_line_indent = Pt(0)
    run = p.add_run('提交仓库：' + REPO)
    set_font(run, size=10.5)
    p2 = doc.add_paragraph()
    p2.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p2.paragraph_format.first_line_indent = Pt(0)
    run = p2.add_run('2026 年 12 月')
    set_font(run, size=10.5)

    # ---- table of contents page
    toc_section = doc.add_section(WD_SECTION.NEW_PAGE)
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(0)
    p.paragraph_format.space_after = Pt(18)
    p.paragraph_format.first_line_indent = Pt(0)
    run = p.add_run('目　录')
    set_font(run, cn='黑体', size=16, bold=True)
    add_toc(doc)

    # ---- body
    body_section = doc.add_section(WD_SECTION.NEW_PAGE)
    for block in BLOCKS[2:]:
        kind = block[0]
        if kind == 'h1':
            add_heading(doc, block[1], 1)
        elif kind == 'h2':
            add_heading(doc, block[1], 2)
        elif kind == 'p':
            add_body(doc, block[1])
        elif kind == 'img':
            add_image(doc, block[1], block[2])
        elif kind == 'code':
            add_code(doc, block[1])
        elif kind == 'bullets':
            add_bullets(doc, block[1])
        elif kind == 'table':
            add_table(doc, block[1], block[2], block[3], block[4], block[5])

    # footers: title and toc pages carry no page number
    for sec in (section, toc_section):
        sec.footer.is_linked_to_previous = False
        for par in sec.footer.paragraphs:
            for run in list(par.runs):
                run._r.getparent().remove(run._r)
    body_section.footer.is_linked_to_previous = False
    set_page_start(body_section, 1)
    add_page_number(body_section.footer)

    props = doc.core_properties
    props.title = 'Backrooms Level 0：第一人称低恐后室场景'
    props.subject = '计算机图形图像处理 上机作业项目说明文档'
    props.author = 'BeDeadlock'
    doc.save(path)


# ---------------------------------------------------------------- markdown ---
def build_markdown(path):
    out = []
    for block in BLOCKS:
        kind = block[0]
        if kind == 'title':
            out.append('# ' + block[1] + '\n')
        elif kind == 'subtitle':
            out.append('**' + block[1] + '**\n')
        elif kind == 'h1':
            out.append('## ' + block[1] + '\n')
        elif kind == 'h2':
            out.append('### ' + block[1] + '\n')
        elif kind == 'p':
            out.append(block[1] + '\n')
        elif kind == 'img':
            out.append('![%s](../screenshots/%s)\n' % (block[2], block[1]))
            out.append('*%s*\n' % block[2])
        elif kind == 'code':
            out.append('```bash')
            out.extend(block[1])
            out.append('```\n')
        elif kind == 'bullets':
            for item in block[1]:
                out.append('- ' + item)
            out.append('')
        elif kind == 'table':
            out.append('*%s*\n' % block[1])
            out.append('| ' + ' | '.join(block[2]) + ' |')
            out.append('| ' + ' | '.join(['---'] * len(block[2])) + ' |')
            for row in block[3]:
                out.append('| ' + ' | '.join(row) + ' |')
            out.append('')
    text = '\n'.join(out)
    while '\n\n\n' in text:
        text = text.replace('\n\n\n', '\n\n')
    with open(path, 'w', encoding='utf-8') as handle:
        handle.write(text)


if __name__ == '__main__':
    os.makedirs(DOCS, exist_ok=True)
    prepare_embed_images()
    build_docx(os.path.join(DOCS, '项目说明文档.docx'))
    build_markdown(os.path.join(DOCS, '项目说明文档.md'))
    print('built docx + md')
