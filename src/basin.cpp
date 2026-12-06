#include "abyss/basin.hpp"

#include "abyss/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <array>
#include <span>

namespace abyss {
namespace {

struct Knot {
    float key;   ///< Depth fraction (walls) or x fraction (floor).
    float value; ///< Matching x fraction (walls) or depth fraction (floor).
};

// Side walls as x fractions per depth fraction and the abyss floor as depth fractions per x
// fraction, generated once by tools/basin/gen_basin.py (fixed seed, then pasted as constants so
// the simulation never evaluates noise): the sunlit surface spans the whole width, the walls close
// in through the twilight zone into a canyon mouth at 76% depth, and the canyon winds left, right
// and back down to the Leviathan's arena (lair at 95.5% depth); layered offsets give rugged
// outcrops and bays.
constexpr std::array left_wall{
    Knot{0.0000F, 0.0000F}, Knot{0.0016F, 0.0040F}, Knot{0.0031F, 0.0040F}, Knot{0.0047F, 0.0040F},
    Knot{0.0063F, 0.0040F}, Knot{0.0078F, 0.0040F}, Knot{0.0094F, 0.0040F}, Knot{0.0109F, 0.0040F},
    Knot{0.0125F, 0.0040F}, Knot{0.0141F, 0.0040F}, Knot{0.0156F, 0.0040F}, Knot{0.0172F, 0.0040F},
    Knot{0.0188F, 0.0040F}, Knot{0.0203F, 0.0040F}, Knot{0.0219F, 0.0039F}, Knot{0.0234F, 0.0035F},
    Knot{0.0250F, 0.0032F}, Knot{0.0266F, 0.0030F}, Knot{0.0281F, 0.0028F}, Knot{0.0297F, 0.0027F},
    Knot{0.0312F, 0.0027F}, Knot{0.0328F, 0.0027F}, Knot{0.0344F, 0.0027F}, Knot{0.0359F, 0.0028F},
    Knot{0.0375F, 0.0029F}, Knot{0.0391F, 0.0030F}, Knot{0.0406F, 0.0031F}, Knot{0.0422F, 0.0031F},
    Knot{0.0438F, 0.0032F}, Knot{0.0453F, 0.0033F}, Knot{0.0469F, 0.0033F}, Knot{0.0484F, 0.0034F},
    Knot{0.0500F, 0.0036F}, Knot{0.0516F, 0.0038F}, Knot{0.0531F, 0.0040F}, Knot{0.0547F, 0.0042F},
    Knot{0.0563F, 0.0044F}, Knot{0.0578F, 0.0047F}, Knot{0.0594F, 0.0050F}, Knot{0.0609F, 0.0054F},
    Knot{0.0625F, 0.0057F}, Knot{0.0641F, 0.0060F}, Knot{0.0656F, 0.0063F}, Knot{0.0672F, 0.0065F},
    Knot{0.0688F, 0.0067F}, Knot{0.0703F, 0.0067F}, Knot{0.0719F, 0.0067F}, Knot{0.0734F, 0.0066F},
    Knot{0.0750F, 0.0065F}, Knot{0.0766F, 0.0063F}, Knot{0.0781F, 0.0061F}, Knot{0.0797F, 0.0059F},
    Knot{0.0813F, 0.0058F}, Knot{0.0828F, 0.0058F}, Knot{0.0844F, 0.0058F}, Knot{0.0859F, 0.0059F},
    Knot{0.0875F, 0.0060F}, Knot{0.0891F, 0.0062F}, Knot{0.0906F, 0.0065F}, Knot{0.0922F, 0.0067F},
    Knot{0.0938F, 0.0069F}, Knot{0.0953F, 0.0071F}, Knot{0.0969F, 0.0073F}, Knot{0.0984F, 0.0073F},
    Knot{0.1000F, 0.0073F}, Knot{0.1016F, 0.0073F}, Knot{0.1031F, 0.0073F}, Knot{0.1047F, 0.0072F},
    Knot{0.1063F, 0.0072F}, Knot{0.1078F, 0.0072F}, Knot{0.1094F, 0.0074F}, Knot{0.1109F, 0.0075F},
    Knot{0.1125F, 0.0078F}, Knot{0.1141F, 0.0082F}, Knot{0.1156F, 0.0086F}, Knot{0.1172F, 0.0091F},
    Knot{0.1188F, 0.0096F}, Knot{0.1203F, 0.0101F}, Knot{0.1219F, 0.0106F}, Knot{0.1234F, 0.0111F},
    Knot{0.1250F, 0.0115F}, Knot{0.1266F, 0.0118F}, Knot{0.1281F, 0.0122F}, Knot{0.1297F, 0.0125F},
    Knot{0.1313F, 0.0128F}, Knot{0.1328F, 0.0132F}, Knot{0.1344F, 0.0135F}, Knot{0.1359F, 0.0139F},
    Knot{0.1375F, 0.0142F}, Knot{0.1391F, 0.0146F}, Knot{0.1406F, 0.0150F}, Knot{0.1422F, 0.0155F},
    Knot{0.1438F, 0.0159F}, Knot{0.1453F, 0.0163F}, Knot{0.1469F, 0.0167F}, Knot{0.1484F, 0.0171F},
    Knot{0.1500F, 0.0175F}, Knot{0.1516F, 0.0179F}, Knot{0.1531F, 0.0182F}, Knot{0.1547F, 0.0185F},
    Knot{0.1562F, 0.0187F}, Knot{0.1578F, 0.0188F}, Knot{0.1594F, 0.0189F}, Knot{0.1609F, 0.0190F},
    Knot{0.1625F, 0.0191F}, Knot{0.1641F, 0.0193F}, Knot{0.1656F, 0.0195F}, Knot{0.1672F, 0.0198F},
    Knot{0.1688F, 0.0202F}, Knot{0.1703F, 0.0208F}, Knot{0.1719F, 0.0214F}, Knot{0.1734F, 0.0221F},
    Knot{0.1750F, 0.0228F}, Knot{0.1766F, 0.0234F}, Knot{0.1781F, 0.0240F}, Knot{0.1797F, 0.0245F},
    Knot{0.1813F, 0.0249F}, Knot{0.1828F, 0.0251F}, Knot{0.1844F, 0.0254F}, Knot{0.1859F, 0.0256F},
    Knot{0.1875F, 0.0257F}, Knot{0.1891F, 0.0258F}, Knot{0.1906F, 0.0259F}, Knot{0.1922F, 0.0260F},
    Knot{0.1938F, 0.0260F}, Knot{0.1953F, 0.0260F}, Knot{0.1969F, 0.0259F}, Knot{0.1984F, 0.0257F},
    Knot{0.2000F, 0.0255F}, Knot{0.2016F, 0.0254F}, Knot{0.2031F, 0.0252F}, Knot{0.2047F, 0.0252F},
    Knot{0.2063F, 0.0251F}, Knot{0.2078F, 0.0252F}, Knot{0.2094F, 0.0253F}, Knot{0.2109F, 0.0254F},
    Knot{0.2125F, 0.0255F}, Knot{0.2141F, 0.0256F}, Knot{0.2156F, 0.0258F}, Knot{0.2172F, 0.0259F},
    Knot{0.2188F, 0.0261F}, Knot{0.2203F, 0.0263F}, Knot{0.2219F, 0.0266F}, Knot{0.2234F, 0.0269F},
    Knot{0.2250F, 0.0272F}, Knot{0.2266F, 0.0275F}, Knot{0.2281F, 0.0278F}, Knot{0.2297F, 0.0281F},
    Knot{0.2313F, 0.0284F}, Knot{0.2328F, 0.0287F}, Knot{0.2344F, 0.0290F}, Knot{0.2359F, 0.0293F},
    Knot{0.2375F, 0.0296F}, Knot{0.2391F, 0.0298F}, Knot{0.2406F, 0.0300F}, Knot{0.2422F, 0.0302F},
    Knot{0.2438F, 0.0303F}, Knot{0.2453F, 0.0304F}, Knot{0.2469F, 0.0305F}, Knot{0.2484F, 0.0306F},
    Knot{0.2500F, 0.0307F}, Knot{0.2516F, 0.0308F}, Knot{0.2531F, 0.0309F}, Knot{0.2547F, 0.0311F},
    Knot{0.2563F, 0.0313F}, Knot{0.2578F, 0.0316F}, Knot{0.2594F, 0.0319F}, Knot{0.2609F, 0.0322F},
    Knot{0.2625F, 0.0325F}, Knot{0.2641F, 0.0328F}, Knot{0.2656F, 0.0332F}, Knot{0.2672F, 0.0338F},
    Knot{0.2687F, 0.0344F}, Knot{0.2703F, 0.0350F}, Knot{0.2719F, 0.0355F}, Knot{0.2734F, 0.0361F},
    Knot{0.2750F, 0.0365F}, Knot{0.2766F, 0.0369F}, Knot{0.2781F, 0.0371F}, Knot{0.2797F, 0.0373F},
    Knot{0.2812F, 0.0374F}, Knot{0.2828F, 0.0375F}, Knot{0.2844F, 0.0375F}, Knot{0.2859F, 0.0375F},
    Knot{0.2875F, 0.0375F}, Knot{0.2891F, 0.0374F}, Knot{0.2906F, 0.0374F}, Knot{0.2922F, 0.0374F},
    Knot{0.2938F, 0.0375F}, Knot{0.2953F, 0.0376F}, Knot{0.2969F, 0.0378F}, Knot{0.2984F, 0.0380F},
    Knot{0.3000F, 0.0383F}, Knot{0.3016F, 0.0385F}, Knot{0.3031F, 0.0387F}, Knot{0.3047F, 0.0388F},
    Knot{0.3063F, 0.0387F}, Knot{0.3078F, 0.0386F}, Knot{0.3094F, 0.0383F}, Knot{0.3109F, 0.0380F},
    Knot{0.3125F, 0.0377F}, Knot{0.3141F, 0.0373F}, Knot{0.3156F, 0.0371F}, Knot{0.3172F, 0.0370F},
    Knot{0.3188F, 0.0370F}, Knot{0.3203F, 0.0372F}, Knot{0.3219F, 0.0374F}, Knot{0.3234F, 0.0376F},
    Knot{0.3250F, 0.0378F}, Knot{0.3266F, 0.0381F}, Knot{0.3281F, 0.0384F}, Knot{0.3297F, 0.0387F},
    Knot{0.3313F, 0.0391F}, Knot{0.3328F, 0.0395F}, Knot{0.3344F, 0.0400F}, Knot{0.3359F, 0.0405F},
    Knot{0.3375F, 0.0411F}, Knot{0.3391F, 0.0417F}, Knot{0.3406F, 0.0424F}, Knot{0.3422F, 0.0433F},
    Knot{0.3438F, 0.0441F}, Knot{0.3453F, 0.0449F}, Knot{0.3469F, 0.0456F}, Knot{0.3484F, 0.0463F},
    Knot{0.3500F, 0.0469F}, Knot{0.3516F, 0.0475F}, Knot{0.3531F, 0.0481F}, Knot{0.3547F, 0.0487F},
    Knot{0.3563F, 0.0492F}, Knot{0.3578F, 0.0497F}, Knot{0.3594F, 0.0502F}, Knot{0.3609F, 0.0506F},
    Knot{0.3625F, 0.0511F}, Knot{0.3641F, 0.0516F}, Knot{0.3656F, 0.0521F}, Knot{0.3672F, 0.0527F},
    Knot{0.3688F, 0.0532F}, Knot{0.3703F, 0.0537F}, Knot{0.3719F, 0.0542F}, Knot{0.3734F, 0.0546F},
    Knot{0.3750F, 0.0549F}, Knot{0.3766F, 0.0550F}, Knot{0.3781F, 0.0551F}, Knot{0.3797F, 0.0551F},
    Knot{0.3813F, 0.0550F}, Knot{0.3828F, 0.0549F}, Knot{0.3844F, 0.0549F}, Knot{0.3859F, 0.0549F},
    Knot{0.3875F, 0.0550F}, Knot{0.3891F, 0.0553F}, Knot{0.3906F, 0.0558F}, Knot{0.3922F, 0.0564F},
    Knot{0.3938F, 0.0571F}, Knot{0.3953F, 0.0578F}, Knot{0.3969F, 0.0586F}, Knot{0.3984F, 0.0593F},
    Knot{0.4000F, 0.0599F}, Knot{0.4016F, 0.0604F}, Knot{0.4031F, 0.0609F}, Knot{0.4047F, 0.0612F},
    Knot{0.4062F, 0.0616F}, Knot{0.4078F, 0.0620F}, Knot{0.4094F, 0.0623F}, Knot{0.4109F, 0.0627F},
    Knot{0.4125F, 0.0631F}, Knot{0.4141F, 0.0635F}, Knot{0.4156F, 0.0640F}, Knot{0.4172F, 0.0645F},
    Knot{0.4188F, 0.0650F}, Knot{0.4203F, 0.0654F}, Knot{0.4219F, 0.0657F}, Knot{0.4234F, 0.0660F},
    Knot{0.4250F, 0.0663F}, Knot{0.4266F, 0.0667F}, Knot{0.4281F, 0.0670F}, Knot{0.4297F, 0.0675F},
    Knot{0.4313F, 0.0680F}, Knot{0.4328F, 0.0685F}, Knot{0.4344F, 0.0689F}, Knot{0.4359F, 0.0694F},
    Knot{0.4375F, 0.0698F}, Knot{0.4391F, 0.0703F}, Knot{0.4406F, 0.0708F}, Knot{0.4422F, 0.0714F},
    Knot{0.4438F, 0.0722F}, Knot{0.4453F, 0.0731F}, Knot{0.4469F, 0.0741F}, Knot{0.4484F, 0.0752F},
    Knot{0.4500F, 0.0763F}, Knot{0.4516F, 0.0775F}, Knot{0.4531F, 0.0786F}, Knot{0.4547F, 0.0797F},
    Knot{0.4563F, 0.0807F}, Knot{0.4578F, 0.0816F}, Knot{0.4594F, 0.0823F}, Knot{0.4609F, 0.0830F},
    Knot{0.4625F, 0.0836F}, Knot{0.4641F, 0.0842F}, Knot{0.4656F, 0.0847F}, Knot{0.4672F, 0.0852F},
    Knot{0.4688F, 0.0857F}, Knot{0.4703F, 0.0861F}, Knot{0.4719F, 0.0866F}, Knot{0.4734F, 0.0870F},
    Knot{0.4750F, 0.0875F}, Knot{0.4766F, 0.0880F}, Knot{0.4781F, 0.0884F}, Knot{0.4797F, 0.0889F},
    Knot{0.4813F, 0.0893F}, Knot{0.4828F, 0.0898F}, Knot{0.4844F, 0.0902F}, Knot{0.4859F, 0.0905F},
    Knot{0.4875F, 0.0908F}, Knot{0.4891F, 0.0909F}, Knot{0.4906F, 0.0910F}, Knot{0.4922F, 0.0910F},
    Knot{0.4938F, 0.0910F}, Knot{0.4953F, 0.0910F}, Knot{0.4969F, 0.0911F}, Knot{0.4984F, 0.0912F},
    Knot{0.5000F, 0.0914F}, Knot{0.5016F, 0.0919F}, Knot{0.5031F, 0.0924F}, Knot{0.5047F, 0.0927F},
    Knot{0.5062F, 0.0931F}, Knot{0.5078F, 0.0934F}, Knot{0.5094F, 0.0937F}, Knot{0.5109F, 0.0940F},
    Knot{0.5125F, 0.0944F}, Knot{0.5141F, 0.0948F}, Knot{0.5156F, 0.0953F}, Knot{0.5172F, 0.0961F},
    Knot{0.5188F, 0.0969F}, Knot{0.5203F, 0.0979F}, Knot{0.5219F, 0.0989F}, Knot{0.5234F, 0.0999F},
    Knot{0.5250F, 0.1008F}, Knot{0.5266F, 0.1015F}, Knot{0.5281F, 0.1021F}, Knot{0.5297F, 0.1024F},
    Knot{0.5312F, 0.1026F}, Knot{0.5328F, 0.1027F}, Knot{0.5344F, 0.1028F}, Knot{0.5359F, 0.1029F},
    Knot{0.5375F, 0.1030F}, Knot{0.5391F, 0.1032F}, Knot{0.5406F, 0.1035F}, Knot{0.5422F, 0.1040F},
    Knot{0.5438F, 0.1046F}, Knot{0.5453F, 0.1054F}, Knot{0.5469F, 0.1062F}, Knot{0.5484F, 0.1071F},
    Knot{0.5500F, 0.1080F}, Knot{0.5516F, 0.1089F}, Knot{0.5531F, 0.1096F}, Knot{0.5547F, 0.1102F},
    Knot{0.5563F, 0.1107F}, Knot{0.5578F, 0.1112F}, Knot{0.5594F, 0.1117F}, Knot{0.5609F, 0.1122F},
    Knot{0.5625F, 0.1128F}, Knot{0.5641F, 0.1134F}, Knot{0.5656F, 0.1140F}, Knot{0.5672F, 0.1145F},
    Knot{0.5687F, 0.1151F}, Knot{0.5703F, 0.1157F}, Knot{0.5719F, 0.1161F}, Knot{0.5734F, 0.1164F},
    Knot{0.5750F, 0.1165F}, Knot{0.5766F, 0.1167F}, Knot{0.5781F, 0.1169F}, Knot{0.5797F, 0.1171F},
    Knot{0.5813F, 0.1176F}, Knot{0.5828F, 0.1182F}, Knot{0.5844F, 0.1190F}, Knot{0.5859F, 0.1199F},
    Knot{0.5875F, 0.1208F}, Knot{0.5891F, 0.1217F}, Knot{0.5906F, 0.1226F}, Knot{0.5922F, 0.1236F},
    Knot{0.5938F, 0.1244F}, Knot{0.5953F, 0.1253F}, Knot{0.5969F, 0.1262F}, Knot{0.5984F, 0.1270F},
    Knot{0.6000F, 0.1278F}, Knot{0.6016F, 0.1286F}, Knot{0.6031F, 0.1293F}, Knot{0.6047F, 0.1299F},
    Knot{0.6063F, 0.1305F}, Knot{0.6078F, 0.1311F}, Knot{0.6094F, 0.1317F}, Knot{0.6109F, 0.1323F},
    Knot{0.6125F, 0.1330F}, Knot{0.6141F, 0.1337F}, Knot{0.6156F, 0.1345F}, Knot{0.6172F, 0.1353F},
    Knot{0.6188F, 0.1361F}, Knot{0.6203F, 0.1371F}, Knot{0.6219F, 0.1386F}, Knot{0.6234F, 0.1402F},
    Knot{0.6250F, 0.1417F}, Knot{0.6266F, 0.1432F}, Knot{0.6281F, 0.1447F}, Knot{0.6297F, 0.1463F},
    Knot{0.6313F, 0.1478F}, Knot{0.6328F, 0.1493F}, Knot{0.6344F, 0.1508F}, Knot{0.6359F, 0.1522F},
    Knot{0.6375F, 0.1535F}, Knot{0.6391F, 0.1547F}, Knot{0.6406F, 0.1559F}, Knot{0.6422F, 0.1570F},
    Knot{0.6438F, 0.1582F}, Knot{0.6453F, 0.1595F}, Knot{0.6469F, 0.1607F}, Knot{0.6484F, 0.1619F},
    Knot{0.6500F, 0.1632F}, Knot{0.6516F, 0.1643F}, Knot{0.6531F, 0.1654F}, Knot{0.6547F, 0.1664F},
    Knot{0.6562F, 0.1673F}, Knot{0.6578F, 0.1683F}, Knot{0.6594F, 0.1692F}, Knot{0.6609F, 0.1705F},
    Knot{0.6625F, 0.1720F}, Knot{0.6641F, 0.1736F}, Knot{0.6656F, 0.1752F}, Knot{0.6672F, 0.1768F},
    Knot{0.6688F, 0.1786F}, Knot{0.6703F, 0.1804F}, Knot{0.6719F, 0.1824F}, Knot{0.6734F, 0.1843F},
    Knot{0.6750F, 0.1863F}, Knot{0.6766F, 0.1882F}, Knot{0.6781F, 0.1901F}, Knot{0.6797F, 0.1918F},
    Knot{0.6813F, 0.1934F}, Knot{0.6828F, 0.1947F}, Knot{0.6844F, 0.1960F}, Knot{0.6859F, 0.1971F},
    Knot{0.6875F, 0.1981F}, Knot{0.6891F, 0.1991F}, Knot{0.6906F, 0.2001F}, Knot{0.6922F, 0.2011F},
    Knot{0.6938F, 0.2021F}, Knot{0.6953F, 0.2031F}, Knot{0.6969F, 0.2041F}, Knot{0.6984F, 0.2050F},
    Knot{0.7000F, 0.2059F}, Knot{0.7016F, 0.2070F}, Knot{0.7031F, 0.2082F}, Knot{0.7047F, 0.2095F},
    Knot{0.7063F, 0.2110F}, Knot{0.7078F, 0.2126F}, Knot{0.7094F, 0.2144F}, Knot{0.7109F, 0.2163F},
    Knot{0.7125F, 0.2183F}, Knot{0.7141F, 0.2203F}, Knot{0.7156F, 0.2225F}, Knot{0.7172F, 0.2248F},
    Knot{0.7188F, 0.2273F}, Knot{0.7203F, 0.2299F}, Knot{0.7219F, 0.2326F}, Knot{0.7234F, 0.2355F},
    Knot{0.7250F, 0.2384F}, Knot{0.7266F, 0.2413F}, Knot{0.7281F, 0.2443F}, Knot{0.7297F, 0.2473F},
    Knot{0.7313F, 0.2503F}, Knot{0.7328F, 0.2534F}, Knot{0.7344F, 0.2564F}, Knot{0.7359F, 0.2595F},
    Knot{0.7375F, 0.2627F}, Knot{0.7391F, 0.2657F}, Knot{0.7406F, 0.2688F}, Knot{0.7422F, 0.2720F},
    Knot{0.7438F, 0.2751F}, Knot{0.7453F, 0.2781F}, Knot{0.7469F, 0.2811F}, Knot{0.7484F, 0.2840F},
    Knot{0.7500F, 0.2868F}, Knot{0.7516F, 0.2895F}, Knot{0.7531F, 0.2921F}, Knot{0.7547F, 0.2947F},
    Knot{0.7563F, 0.2973F}, Knot{0.7578F, 0.2998F}, Knot{0.7594F, 0.3022F}, Knot{0.7609F, 0.3018F},
    Knot{0.7625F, 0.3021F}, Knot{0.7641F, 0.3027F}, Knot{0.7656F, 0.3036F}, Knot{0.7672F, 0.3047F},
    Knot{0.7688F, 0.3060F}, Knot{0.7703F, 0.3075F}, Knot{0.7719F, 0.3092F}, Knot{0.7734F, 0.3110F},
    Knot{0.7750F, 0.3130F}, Knot{0.7766F, 0.3151F}, Knot{0.7781F, 0.3174F}, Knot{0.7797F, 0.3196F},
    Knot{0.7812F, 0.3220F}, Knot{0.7828F, 0.3243F}, Knot{0.7844F, 0.3267F}, Knot{0.7859F, 0.3290F},
    Knot{0.7875F, 0.3312F}, Knot{0.7891F, 0.3333F}, Knot{0.7906F, 0.3352F}, Knot{0.7922F, 0.3370F},
    Knot{0.7938F, 0.3386F}, Knot{0.7953F, 0.3401F}, Knot{0.7969F, 0.3413F}, Knot{0.7984F, 0.3422F},
    Knot{0.8000F, 0.3428F}, Knot{0.8016F, 0.3427F}, Knot{0.8031F, 0.3415F}, Knot{0.8047F, 0.3392F},
    Knot{0.8063F, 0.3360F}, Knot{0.8078F, 0.3320F}, Knot{0.8094F, 0.3273F}, Knot{0.8109F, 0.3219F},
    Knot{0.8125F, 0.3158F}, Knot{0.8141F, 0.3093F}, Knot{0.8156F, 0.3021F}, Knot{0.8172F, 0.2946F},
    Knot{0.8188F, 0.2866F}, Knot{0.8203F, 0.2782F}, Knot{0.8219F, 0.2696F}, Knot{0.8234F, 0.2608F},
    Knot{0.8250F, 0.2519F}, Knot{0.8266F, 0.2430F}, Knot{0.8281F, 0.2341F}, Knot{0.8297F, 0.2254F},
    Knot{0.8313F, 0.2169F}, Knot{0.8328F, 0.2086F}, Knot{0.8344F, 0.2007F}, Knot{0.8359F, 0.1931F},
    Knot{0.8375F, 0.1858F}, Knot{0.8391F, 0.1791F}, Knot{0.8406F, 0.1729F}, Knot{0.8422F, 0.1674F},
    Knot{0.8438F, 0.1627F}, Knot{0.8453F, 0.1589F}, Knot{0.8469F, 0.1560F}, Knot{0.8484F, 0.1543F},
    Knot{0.8500F, 0.1536F}, Knot{0.8516F, 0.1543F}, Knot{0.8531F, 0.1563F}, Knot{0.8547F, 0.1596F},
    Knot{0.8563F, 0.1640F}, Knot{0.8578F, 0.1695F}, Knot{0.8594F, 0.1759F}, Knot{0.8609F, 0.1830F},
    Knot{0.8625F, 0.1909F}, Knot{0.8641F, 0.1995F}, Knot{0.8656F, 0.2089F}, Knot{0.8672F, 0.2188F},
    Knot{0.8688F, 0.2292F}, Knot{0.8703F, 0.2401F}, Knot{0.8719F, 0.2513F}, Knot{0.8734F, 0.2628F},
    Knot{0.8750F, 0.2745F}, Knot{0.8766F, 0.2863F}, Knot{0.8781F, 0.2981F}, Knot{0.8797F, 0.3098F},
    Knot{0.8813F, 0.3213F}, Knot{0.8828F, 0.3327F}, Knot{0.8844F, 0.3439F}, Knot{0.8859F, 0.3547F},
    Knot{0.8875F, 0.3653F}, Knot{0.8891F, 0.3754F}, Knot{0.8906F, 0.3849F}, Knot{0.8922F, 0.3938F},
    Knot{0.8938F, 0.4020F}, Knot{0.8953F, 0.4094F}, Knot{0.8969F, 0.4160F}, Knot{0.8984F, 0.4216F},
    Knot{0.9000F, 0.4262F}, Knot{0.9016F, 0.4298F}, Knot{0.9031F, 0.4321F}, Knot{0.9047F, 0.4332F},
    Knot{0.9062F, 0.4328F}, Knot{0.9078F, 0.4304F}, Knot{0.9094F, 0.4262F}, Knot{0.9109F, 0.4203F},
    Knot{0.9125F, 0.4129F}, Knot{0.9141F, 0.4042F}, Knot{0.9156F, 0.3944F}, Knot{0.9172F, 0.3837F},
    Knot{0.9188F, 0.3723F}, Knot{0.9203F, 0.3604F}, Knot{0.9219F, 0.3483F}, Knot{0.9234F, 0.3360F},
    Knot{0.9250F, 0.3239F}, Knot{0.9266F, 0.3120F}, Knot{0.9281F, 0.3006F}, Knot{0.9297F, 0.2899F},
    Knot{0.9313F, 0.2800F}, Knot{0.9328F, 0.2710F}, Knot{0.9344F, 0.2633F}, Knot{0.9359F, 0.2570F},
    Knot{0.9375F, 0.2523F}, Knot{0.9391F, 0.2495F}, Knot{0.9406F, 0.2488F}, Knot{0.9422F, 0.2494F},
    Knot{0.9438F, 0.2513F}, Knot{0.9453F, 0.2542F}, Knot{0.9469F, 0.2580F}, Knot{0.9484F, 0.2627F},
    Knot{0.9500F, 0.2680F}, Knot{0.9516F, 0.2738F}, Knot{0.9531F, 0.2799F}, Knot{0.9547F, 0.2861F},
    Knot{0.9563F, 0.2923F}, Knot{0.9578F, 0.2983F}, Knot{0.9594F, 0.3040F}, Knot{0.9609F, 0.3093F},
    Knot{0.9625F, 0.3140F}, Knot{0.9641F, 0.3181F}, Knot{0.9656F, 0.3215F}, Knot{0.9672F, 0.3240F},
    Knot{0.9688F, 0.3255F}, Knot{0.9703F, 0.3260F}, Knot{0.9719F, 0.3262F}, Knot{0.9734F, 0.3267F},
    Knot{0.9750F, 0.3274F}, Knot{0.9766F, 0.3282F}, Knot{0.9781F, 0.3291F}, Knot{0.9797F, 0.3301F},
    Knot{0.9813F, 0.3312F}, Knot{0.9828F, 0.3323F}, Knot{0.9844F, 0.3334F}, Knot{0.9859F, 0.3346F},
    Knot{0.9875F, 0.3357F}, Knot{0.9891F, 0.3368F}, Knot{0.9906F, 0.3378F}, Knot{0.9922F, 0.3388F},
    Knot{0.9938F, 0.3397F}, Knot{0.9953F, 0.3404F}, Knot{0.9969F, 0.3410F}, Knot{0.9984F, 0.3413F},
    Knot{1.0000F, 0.3415F},
};
constexpr std::array right_wall{
    Knot{0.0000F, 1.0000F}, Knot{0.0016F, 0.9985F}, Knot{0.0031F, 0.9985F}, Knot{0.0047F, 0.9985F},
    Knot{0.0063F, 0.9986F}, Knot{0.0078F, 0.9987F}, Knot{0.0094F, 0.9988F}, Knot{0.0109F, 0.9989F},
    Knot{0.0125F, 0.9989F}, Knot{0.0141F, 0.9989F}, Knot{0.0156F, 0.9989F}, Knot{0.0172F, 0.9988F},
    Knot{0.0188F, 0.9987F}, Knot{0.0203F, 0.9985F}, Knot{0.0219F, 0.9984F}, Knot{0.0234F, 0.9983F},
    Knot{0.0250F, 0.9982F}, Knot{0.0266F, 0.9981F}, Knot{0.0281F, 0.9980F}, Knot{0.0297F, 0.9980F},
    Knot{0.0312F, 0.9979F}, Knot{0.0328F, 0.9977F}, Knot{0.0344F, 0.9976F}, Knot{0.0359F, 0.9974F},
    Knot{0.0375F, 0.9972F}, Knot{0.0391F, 0.9971F}, Knot{0.0406F, 0.9969F}, Knot{0.0422F, 0.9968F},
    Knot{0.0438F, 0.9966F}, Knot{0.0453F, 0.9965F}, Knot{0.0469F, 0.9963F}, Knot{0.0484F, 0.9962F},
    Knot{0.0500F, 0.9961F}, Knot{0.0516F, 0.9959F}, Knot{0.0531F, 0.9957F}, Knot{0.0547F, 0.9955F},
    Knot{0.0563F, 0.9953F}, Knot{0.0578F, 0.9951F}, Knot{0.0594F, 0.9948F}, Knot{0.0609F, 0.9944F},
    Knot{0.0625F, 0.9940F}, Knot{0.0641F, 0.9936F}, Knot{0.0656F, 0.9932F}, Knot{0.0672F, 0.9928F},
    Knot{0.0688F, 0.9925F}, Knot{0.0703F, 0.9923F}, Knot{0.0719F, 0.9922F}, Knot{0.0734F, 0.9922F},
    Knot{0.0750F, 0.9922F}, Knot{0.0766F, 0.9922F}, Knot{0.0781F, 0.9923F}, Knot{0.0797F, 0.9923F},
    Knot{0.0813F, 0.9922F}, Knot{0.0828F, 0.9921F}, Knot{0.0844F, 0.9919F}, Knot{0.0859F, 0.9917F},
    Knot{0.0875F, 0.9915F}, Knot{0.0891F, 0.9912F}, Knot{0.0906F, 0.9909F}, Knot{0.0922F, 0.9907F},
    Knot{0.0938F, 0.9904F}, Knot{0.0953F, 0.9902F}, Knot{0.0969F, 0.9900F}, Knot{0.0984F, 0.9897F},
    Knot{0.1000F, 0.9894F}, Knot{0.1016F, 0.9891F}, Knot{0.1031F, 0.9888F}, Knot{0.1047F, 0.9885F},
    Knot{0.1063F, 0.9882F}, Knot{0.1078F, 0.9879F}, Knot{0.1094F, 0.9877F}, Knot{0.1109F, 0.9875F},
    Knot{0.1125F, 0.9873F}, Knot{0.1141F, 0.9872F}, Knot{0.1156F, 0.9870F}, Knot{0.1172F, 0.9869F},
    Knot{0.1188F, 0.9868F}, Knot{0.1203F, 0.9866F}, Knot{0.1219F, 0.9865F}, Knot{0.1234F, 0.9864F},
    Knot{0.1250F, 0.9864F}, Knot{0.1266F, 0.9863F}, Knot{0.1281F, 0.9863F}, Knot{0.1297F, 0.9864F},
    Knot{0.1313F, 0.9866F}, Knot{0.1328F, 0.9867F}, Knot{0.1344F, 0.9869F}, Knot{0.1359F, 0.9870F},
    Knot{0.1375F, 0.9871F}, Knot{0.1391F, 0.9871F}, Knot{0.1406F, 0.9871F}, Knot{0.1422F, 0.9871F},
    Knot{0.1438F, 0.9871F}, Knot{0.1453F, 0.9870F}, Knot{0.1469F, 0.9869F}, Knot{0.1484F, 0.9867F},
    Knot{0.1500F, 0.9866F}, Knot{0.1516F, 0.9865F}, Knot{0.1531F, 0.9863F}, Knot{0.1547F, 0.9862F},
    Knot{0.1562F, 0.9861F}, Knot{0.1578F, 0.9859F}, Knot{0.1594F, 0.9858F}, Knot{0.1609F, 0.9857F},
    Knot{0.1625F, 0.9855F}, Knot{0.1641F, 0.9854F}, Knot{0.1656F, 0.9852F}, Knot{0.1672F, 0.9851F},
    Knot{0.1688F, 0.9848F}, Knot{0.1703F, 0.9845F}, Knot{0.1719F, 0.9842F}, Knot{0.1734F, 0.9838F},
    Knot{0.1750F, 0.9835F}, Knot{0.1766F, 0.9832F}, Knot{0.1781F, 0.9829F}, Knot{0.1797F, 0.9828F},
    Knot{0.1813F, 0.9829F}, Knot{0.1828F, 0.9831F}, Knot{0.1844F, 0.9835F}, Knot{0.1859F, 0.9840F},
    Knot{0.1875F, 0.9845F}, Knot{0.1891F, 0.9851F}, Knot{0.1906F, 0.9856F}, Knot{0.1922F, 0.9860F},
    Knot{0.1938F, 0.9862F}, Knot{0.1953F, 0.9863F}, Knot{0.1969F, 0.9863F}, Knot{0.1984F, 0.9863F},
    Knot{0.2000F, 0.9861F}, Knot{0.2016F, 0.9859F}, Knot{0.2031F, 0.9857F}, Knot{0.2047F, 0.9854F},
    Knot{0.2063F, 0.9852F}, Knot{0.2078F, 0.9849F}, Knot{0.2094F, 0.9847F}, Knot{0.2109F, 0.9845F},
    Knot{0.2125F, 0.9841F}, Knot{0.2141F, 0.9837F}, Knot{0.2156F, 0.9831F}, Knot{0.2172F, 0.9826F},
    Knot{0.2188F, 0.9821F}, Knot{0.2203F, 0.9816F}, Knot{0.2219F, 0.9811F}, Knot{0.2234F, 0.9806F},
    Knot{0.2250F, 0.9802F}, Knot{0.2266F, 0.9798F}, Knot{0.2281F, 0.9795F}, Knot{0.2297F, 0.9791F},
    Knot{0.2313F, 0.9788F}, Knot{0.2328F, 0.9784F}, Knot{0.2344F, 0.9779F}, Knot{0.2359F, 0.9774F},
    Knot{0.2375F, 0.9768F}, Knot{0.2391F, 0.9761F}, Knot{0.2406F, 0.9754F}, Knot{0.2422F, 0.9746F},
    Knot{0.2438F, 0.9738F}, Knot{0.2453F, 0.9729F}, Knot{0.2469F, 0.9721F}, Knot{0.2484F, 0.9714F},
    Knot{0.2500F, 0.9707F}, Knot{0.2516F, 0.9701F}, Knot{0.2531F, 0.9696F}, Knot{0.2547F, 0.9692F},
    Knot{0.2563F, 0.9688F}, Knot{0.2578F, 0.9684F}, Knot{0.2594F, 0.9681F}, Knot{0.2609F, 0.9678F},
    Knot{0.2625F, 0.9675F}, Knot{0.2641F, 0.9671F}, Knot{0.2656F, 0.9665F}, Knot{0.2672F, 0.9659F},
    Knot{0.2687F, 0.9653F}, Knot{0.2703F, 0.9646F}, Knot{0.2719F, 0.9639F}, Knot{0.2734F, 0.9632F},
    Knot{0.2750F, 0.9626F}, Knot{0.2766F, 0.9620F}, Knot{0.2781F, 0.9616F}, Knot{0.2797F, 0.9613F},
    Knot{0.2812F, 0.9610F}, Knot{0.2828F, 0.9607F}, Knot{0.2844F, 0.9605F}, Knot{0.2859F, 0.9603F},
    Knot{0.2875F, 0.9601F}, Knot{0.2891F, 0.9597F}, Knot{0.2906F, 0.9593F}, Knot{0.2922F, 0.9588F},
    Knot{0.2938F, 0.9582F}, Knot{0.2953F, 0.9575F}, Knot{0.2969F, 0.9567F}, Knot{0.2984F, 0.9559F},
    Knot{0.3000F, 0.9551F}, Knot{0.3016F, 0.9543F}, Knot{0.3031F, 0.9535F}, Knot{0.3047F, 0.9528F},
    Knot{0.3063F, 0.9522F}, Knot{0.3078F, 0.9518F}, Knot{0.3094F, 0.9515F}, Knot{0.3109F, 0.9513F},
    Knot{0.3125F, 0.9512F}, Knot{0.3141F, 0.9512F}, Knot{0.3156F, 0.9512F}, Knot{0.3172F, 0.9512F},
    Knot{0.3188F, 0.9511F}, Knot{0.3203F, 0.9509F}, Knot{0.3219F, 0.9509F}, Knot{0.3234F, 0.9509F},
    Knot{0.3250F, 0.9509F}, Knot{0.3266F, 0.9510F}, Knot{0.3281F, 0.9511F}, Knot{0.3297F, 0.9511F},
    Knot{0.3313F, 0.9509F}, Knot{0.3328F, 0.9506F}, Knot{0.3344F, 0.9502F}, Knot{0.3359F, 0.9499F},
    Knot{0.3375F, 0.9496F}, Knot{0.3391F, 0.9493F}, Knot{0.3406F, 0.9491F}, Knot{0.3422F, 0.9488F},
    Knot{0.3438F, 0.9485F}, Knot{0.3453F, 0.9482F}, Knot{0.3469F, 0.9479F}, Knot{0.3484F, 0.9476F},
    Knot{0.3500F, 0.9471F}, Knot{0.3516F, 0.9464F}, Knot{0.3531F, 0.9458F}, Knot{0.3547F, 0.9450F},
    Knot{0.3563F, 0.9443F}, Knot{0.3578F, 0.9437F}, Knot{0.3594F, 0.9432F}, Knot{0.3609F, 0.9429F},
    Knot{0.3625F, 0.9427F}, Knot{0.3641F, 0.9426F}, Knot{0.3656F, 0.9424F}, Knot{0.3672F, 0.9422F},
    Knot{0.3688F, 0.9421F}, Knot{0.3703F, 0.9420F}, Knot{0.3719F, 0.9420F}, Knot{0.3734F, 0.9420F},
    Knot{0.3750F, 0.9420F}, Knot{0.3766F, 0.9422F}, Knot{0.3781F, 0.9423F}, Knot{0.3797F, 0.9426F},
    Knot{0.3813F, 0.9428F}, Knot{0.3828F, 0.9430F}, Knot{0.3844F, 0.9431F}, Knot{0.3859F, 0.9432F},
    Knot{0.3875F, 0.9432F}, Knot{0.3891F, 0.9430F}, Knot{0.3906F, 0.9427F}, Knot{0.3922F, 0.9423F},
    Knot{0.3938F, 0.9419F}, Knot{0.3953F, 0.9413F}, Knot{0.3969F, 0.9406F}, Knot{0.3984F, 0.9398F},
    Knot{0.4000F, 0.9390F}, Knot{0.4016F, 0.9383F}, Knot{0.4031F, 0.9376F}, Knot{0.4047F, 0.9368F},
    Knot{0.4062F, 0.9360F}, Knot{0.4078F, 0.9350F}, Knot{0.4094F, 0.9341F}, Knot{0.4109F, 0.9331F},
    Knot{0.4125F, 0.9321F}, Knot{0.4141F, 0.9311F}, Knot{0.4156F, 0.9302F}, Knot{0.4172F, 0.9293F},
    Knot{0.4188F, 0.9285F}, Knot{0.4203F, 0.9278F}, Knot{0.4219F, 0.9272F}, Knot{0.4234F, 0.9267F},
    Knot{0.4250F, 0.9262F}, Knot{0.4266F, 0.9258F}, Knot{0.4281F, 0.9255F}, Knot{0.4297F, 0.9253F},
    Knot{0.4313F, 0.9250F}, Knot{0.4328F, 0.9246F}, Knot{0.4344F, 0.9242F}, Knot{0.4359F, 0.9237F},
    Knot{0.4375F, 0.9233F}, Knot{0.4391F, 0.9228F}, Knot{0.4406F, 0.9224F}, Knot{0.4422F, 0.9221F},
    Knot{0.4438F, 0.9218F}, Knot{0.4453F, 0.9217F}, Knot{0.4469F, 0.9217F}, Knot{0.4484F, 0.9219F},
    Knot{0.4500F, 0.9222F}, Knot{0.4516F, 0.9225F}, Knot{0.4531F, 0.9228F}, Knot{0.4547F, 0.9230F},
    Knot{0.4563F, 0.9232F}, Knot{0.4578F, 0.9231F}, Knot{0.4594F, 0.9229F}, Knot{0.4609F, 0.9226F},
    Knot{0.4625F, 0.9222F}, Knot{0.4641F, 0.9218F}, Knot{0.4656F, 0.9214F}, Knot{0.4672F, 0.9210F},
    Knot{0.4688F, 0.9205F}, Knot{0.4703F, 0.9200F}, Knot{0.4719F, 0.9193F}, Knot{0.4734F, 0.9186F},
    Knot{0.4750F, 0.9178F}, Knot{0.4766F, 0.9168F}, Knot{0.4781F, 0.9158F}, Knot{0.4797F, 0.9147F},
    Knot{0.4813F, 0.9137F}, Knot{0.4828F, 0.9127F}, Knot{0.4844F, 0.9118F}, Knot{0.4859F, 0.9111F},
    Knot{0.4875F, 0.9105F}, Knot{0.4891F, 0.9101F}, Knot{0.4906F, 0.9099F}, Knot{0.4922F, 0.9097F},
    Knot{0.4938F, 0.9096F}, Knot{0.4953F, 0.9095F}, Knot{0.4969F, 0.9094F}, Knot{0.4984F, 0.9091F},
    Knot{0.5000F, 0.9087F}, Knot{0.5016F, 0.9082F}, Knot{0.5031F, 0.9076F}, Knot{0.5047F, 0.9069F},
    Knot{0.5062F, 0.9062F}, Knot{0.5078F, 0.9055F}, Knot{0.5094F, 0.9048F}, Knot{0.5109F, 0.9042F},
    Knot{0.5125F, 0.9036F}, Knot{0.5141F, 0.9031F}, Knot{0.5156F, 0.9027F}, Knot{0.5172F, 0.9022F},
    Knot{0.5188F, 0.9018F}, Knot{0.5203F, 0.9013F}, Knot{0.5219F, 0.9009F}, Knot{0.5234F, 0.9004F},
    Knot{0.5250F, 0.8999F}, Knot{0.5266F, 0.8995F}, Knot{0.5281F, 0.8990F}, Knot{0.5297F, 0.8986F},
    Knot{0.5312F, 0.8983F}, Knot{0.5328F, 0.8980F}, Knot{0.5344F, 0.8977F}, Knot{0.5359F, 0.8975F},
    Knot{0.5375F, 0.8972F}, Knot{0.5391F, 0.8969F}, Knot{0.5406F, 0.8965F}, Knot{0.5422F, 0.8961F},
    Knot{0.5438F, 0.8954F}, Knot{0.5453F, 0.8946F}, Knot{0.5469F, 0.8937F}, Knot{0.5484F, 0.8928F},
    Knot{0.5500F, 0.8918F}, Knot{0.5516F, 0.8909F}, Knot{0.5531F, 0.8900F}, Knot{0.5547F, 0.8893F},
    Knot{0.5563F, 0.8888F}, Knot{0.5578F, 0.8884F}, Knot{0.5594F, 0.8882F}, Knot{0.5609F, 0.8881F},
    Knot{0.5625F, 0.8880F}, Knot{0.5641F, 0.8879F}, Knot{0.5656F, 0.8878F}, Knot{0.5672F, 0.8876F},
    Knot{0.5687F, 0.8872F}, Knot{0.5703F, 0.8866F}, Knot{0.5719F, 0.8859F}, Knot{0.5734F, 0.8850F},
    Knot{0.5750F, 0.8839F}, Knot{0.5766F, 0.8828F}, Knot{0.5781F, 0.8817F}, Knot{0.5797F, 0.8807F},
    Knot{0.5813F, 0.8797F}, Knot{0.5828F, 0.8790F}, Knot{0.5844F, 0.8783F}, Knot{0.5859F, 0.8778F},
    Knot{0.5875F, 0.8772F}, Knot{0.5891F, 0.8767F}, Knot{0.5906F, 0.8762F}, Knot{0.5922F, 0.8757F},
    Knot{0.5938F, 0.8752F}, Knot{0.5953F, 0.8746F}, Knot{0.5969F, 0.8740F}, Knot{0.5984F, 0.8735F},
    Knot{0.6000F, 0.8731F}, Knot{0.6016F, 0.8729F}, Knot{0.6031F, 0.8727F}, Knot{0.6047F, 0.8725F},
    Knot{0.6063F, 0.8723F}, Knot{0.6078F, 0.8721F}, Knot{0.6094F, 0.8718F}, Knot{0.6109F, 0.8714F},
    Knot{0.6125F, 0.8709F}, Knot{0.6141F, 0.8705F}, Knot{0.6156F, 0.8701F}, Knot{0.6172F, 0.8697F},
    Knot{0.6188F, 0.8694F}, Knot{0.6203F, 0.8688F}, Knot{0.6219F, 0.8676F}, Knot{0.6234F, 0.8663F},
    Knot{0.6250F, 0.8651F}, Knot{0.6266F, 0.8638F}, Knot{0.6281F, 0.8623F}, Knot{0.6297F, 0.8606F},
    Knot{0.6313F, 0.8589F}, Knot{0.6328F, 0.8571F}, Knot{0.6344F, 0.8553F}, Knot{0.6359F, 0.8536F},
    Knot{0.6375F, 0.8519F}, Knot{0.6391F, 0.8503F}, Knot{0.6406F, 0.8489F}, Knot{0.6422F, 0.8475F},
    Knot{0.6438F, 0.8461F}, Knot{0.6453F, 0.8446F}, Knot{0.6469F, 0.8431F}, Knot{0.6484F, 0.8416F},
    Knot{0.6500F, 0.8399F}, Knot{0.6516F, 0.8382F}, Knot{0.6531F, 0.8363F}, Knot{0.6547F, 0.8343F},
    Knot{0.6562F, 0.8322F}, Knot{0.6578F, 0.8301F}, Knot{0.6594F, 0.8280F}, Knot{0.6609F, 0.8256F},
    Knot{0.6625F, 0.8230F}, Knot{0.6641F, 0.8204F}, Knot{0.6656F, 0.8178F}, Knot{0.6672F, 0.8154F},
    Knot{0.6688F, 0.8129F}, Knot{0.6703F, 0.8105F}, Knot{0.6719F, 0.8081F}, Knot{0.6734F, 0.8057F},
    Knot{0.6750F, 0.8034F}, Knot{0.6766F, 0.8011F}, Knot{0.6781F, 0.7989F}, Knot{0.6797F, 0.7968F},
    Knot{0.6813F, 0.7948F}, Knot{0.6828F, 0.7928F}, Knot{0.6844F, 0.7909F}, Knot{0.6859F, 0.7890F},
    Knot{0.6875F, 0.7871F}, Knot{0.6891F, 0.7853F}, Knot{0.6906F, 0.7835F}, Knot{0.6922F, 0.7818F},
    Knot{0.6938F, 0.7801F}, Knot{0.6953F, 0.7785F}, Knot{0.6969F, 0.7770F}, Knot{0.6984F, 0.7757F},
    Knot{0.7000F, 0.7745F}, Knot{0.7016F, 0.7731F}, Knot{0.7031F, 0.7717F}, Knot{0.7047F, 0.7703F},
    Knot{0.7063F, 0.7687F}, Knot{0.7078F, 0.7671F}, Knot{0.7094F, 0.7652F}, Knot{0.7109F, 0.7634F},
    Knot{0.7125F, 0.7615F}, Knot{0.7141F, 0.7596F}, Knot{0.7156F, 0.7577F}, Knot{0.7172F, 0.7558F},
    Knot{0.7188F, 0.7538F}, Knot{0.7203F, 0.7518F}, Knot{0.7219F, 0.7499F}, Knot{0.7234F, 0.7479F},
    Knot{0.7250F, 0.7460F}, Knot{0.7266F, 0.7441F}, Knot{0.7281F, 0.7422F}, Knot{0.7297F, 0.7404F},
    Knot{0.7313F, 0.7385F}, Knot{0.7328F, 0.7367F}, Knot{0.7344F, 0.7348F}, Knot{0.7359F, 0.7329F},
    Knot{0.7375F, 0.7310F}, Knot{0.7391F, 0.7291F}, Knot{0.7406F, 0.7272F}, Knot{0.7422F, 0.7251F},
    Knot{0.7438F, 0.7231F}, Knot{0.7453F, 0.7211F}, Knot{0.7469F, 0.7192F}, Knot{0.7484F, 0.7172F},
    Knot{0.7500F, 0.7153F}, Knot{0.7516F, 0.7132F}, Knot{0.7531F, 0.7108F}, Knot{0.7547F, 0.7082F},
    Knot{0.7563F, 0.7054F}, Knot{0.7578F, 0.7026F}, Knot{0.7594F, 0.6998F}, Knot{0.7609F, 0.6991F},
    Knot{0.7625F, 0.6984F}, Knot{0.7641F, 0.6974F}, Knot{0.7656F, 0.6961F}, Knot{0.7672F, 0.6944F},
    Knot{0.7688F, 0.6924F}, Knot{0.7703F, 0.6900F}, Knot{0.7719F, 0.6874F}, Knot{0.7734F, 0.6846F},
    Knot{0.7750F, 0.6816F}, Knot{0.7766F, 0.6784F}, Knot{0.7781F, 0.6750F}, Knot{0.7797F, 0.6717F},
    Knot{0.7812F, 0.6683F}, Knot{0.7828F, 0.6651F}, Knot{0.7844F, 0.6619F}, Knot{0.7859F, 0.6589F},
    Knot{0.7875F, 0.6560F}, Knot{0.7891F, 0.6534F}, Knot{0.7906F, 0.6509F}, Knot{0.7922F, 0.6487F},
    Knot{0.7938F, 0.6470F}, Knot{0.7953F, 0.6456F}, Knot{0.7969F, 0.6448F}, Knot{0.7984F, 0.6444F},
    Knot{0.8000F, 0.6445F}, Knot{0.8016F, 0.6444F}, Knot{0.8031F, 0.6434F}, Knot{0.8047F, 0.6416F},
    Knot{0.8063F, 0.6390F}, Knot{0.8078F, 0.6356F}, Knot{0.8094F, 0.6316F}, Knot{0.8109F, 0.6270F},
    Knot{0.8125F, 0.6218F}, Knot{0.8141F, 0.6161F}, Knot{0.8156F, 0.6101F}, Knot{0.8172F, 0.6037F},
    Knot{0.8188F, 0.5971F}, Knot{0.8203F, 0.5902F}, Knot{0.8219F, 0.5831F}, Knot{0.8234F, 0.5757F},
    Knot{0.8250F, 0.5683F}, Knot{0.8266F, 0.5609F}, Knot{0.8281F, 0.5535F}, Knot{0.8297F, 0.5462F},
    Knot{0.8313F, 0.5392F}, Knot{0.8328F, 0.5325F}, Knot{0.8344F, 0.5261F}, Knot{0.8359F, 0.5202F},
    Knot{0.8375F, 0.5148F}, Knot{0.8391F, 0.5099F}, Knot{0.8406F, 0.5055F}, Knot{0.8422F, 0.5017F},
    Knot{0.8438F, 0.4985F}, Knot{0.8453F, 0.4959F}, Knot{0.8469F, 0.4939F}, Knot{0.8484F, 0.4927F},
    Knot{0.8500F, 0.4922F}, Knot{0.8516F, 0.4930F}, Knot{0.8531F, 0.4953F}, Knot{0.8547F, 0.4992F},
    Knot{0.8563F, 0.5045F}, Knot{0.8578F, 0.5112F}, Knot{0.8594F, 0.5191F}, Knot{0.8609F, 0.5282F},
    Knot{0.8625F, 0.5383F}, Knot{0.8641F, 0.5494F}, Knot{0.8656F, 0.5612F}, Knot{0.8672F, 0.5738F},
    Knot{0.8688F, 0.5870F}, Knot{0.8703F, 0.6007F}, Knot{0.8719F, 0.6149F}, Knot{0.8734F, 0.6295F},
    Knot{0.8750F, 0.6444F}, Knot{0.8766F, 0.6594F}, Knot{0.8781F, 0.6746F}, Knot{0.8797F, 0.6897F},
    Knot{0.8813F, 0.7046F}, Knot{0.8828F, 0.7193F}, Knot{0.8844F, 0.7337F}, Knot{0.8859F, 0.7477F},
    Knot{0.8875F, 0.7611F}, Knot{0.8891F, 0.7739F}, Knot{0.8906F, 0.7861F}, Knot{0.8922F, 0.7976F},
    Knot{0.8938F, 0.8083F}, Knot{0.8953F, 0.8180F}, Knot{0.8969F, 0.8265F}, Knot{0.8984F, 0.8338F},
    Knot{0.9000F, 0.8397F}, Knot{0.9016F, 0.8441F}, Knot{0.9031F, 0.8467F}, Knot{0.9047F, 0.8477F},
    Knot{0.9062F, 0.8466F}, Knot{0.9078F, 0.8429F}, Knot{0.9094F, 0.8368F}, Knot{0.9109F, 0.8286F},
    Knot{0.9125F, 0.8185F}, Knot{0.9141F, 0.8068F}, Knot{0.9156F, 0.7938F}, Knot{0.9172F, 0.7798F},
    Knot{0.9188F, 0.7648F}, Knot{0.9203F, 0.7492F}, Knot{0.9219F, 0.7332F}, Knot{0.9234F, 0.7171F},
    Knot{0.9250F, 0.7011F}, Knot{0.9266F, 0.6856F}, Knot{0.9281F, 0.6708F}, Knot{0.9297F, 0.6570F},
    Knot{0.9313F, 0.6445F}, Knot{0.9328F, 0.6335F}, Knot{0.9344F, 0.6241F}, Knot{0.9359F, 0.6168F},
    Knot{0.9375F, 0.6116F}, Knot{0.9391F, 0.6089F}, Knot{0.9406F, 0.6086F}, Knot{0.9422F, 0.6086F},
    Knot{0.9438F, 0.6086F}, Knot{0.9453F, 0.6084F}, Knot{0.9469F, 0.6080F}, Knot{0.9484F, 0.6075F},
    Knot{0.9500F, 0.6070F}, Knot{0.9516F, 0.6063F}, Knot{0.9531F, 0.6056F}, Knot{0.9547F, 0.6048F},
    Knot{0.9563F, 0.6041F}, Knot{0.9578F, 0.6034F}, Knot{0.9594F, 0.6027F}, Knot{0.9609F, 0.6022F},
    Knot{0.9625F, 0.6017F}, Knot{0.9641F, 0.6013F}, Knot{0.9656F, 0.6010F}, Knot{0.9672F, 0.6007F},
    Knot{0.9688F, 0.6005F}, Knot{0.9703F, 0.6003F}, Knot{0.9719F, 0.5999F}, Knot{0.9734F, 0.5990F},
    Knot{0.9750F, 0.5979F}, Knot{0.9766F, 0.5966F}, Knot{0.9781F, 0.5951F}, Knot{0.9797F, 0.5934F},
    Knot{0.9813F, 0.5916F}, Knot{0.9828F, 0.5898F}, Knot{0.9844F, 0.5878F}, Knot{0.9859F, 0.5859F},
    Knot{0.9875F, 0.5840F}, Knot{0.9891F, 0.5821F}, Knot{0.9906F, 0.5803F}, Knot{0.9922F, 0.5787F},
    Knot{0.9938F, 0.5773F}, Knot{0.9953F, 0.5761F}, Knot{0.9969F, 0.5752F}, Knot{0.9984F, 0.5746F},
    Knot{1.0000F, 0.5744F},
};
constexpr std::array floor_line{
    Knot{0.3000F, 0.9633F}, Knot{0.3020F, 0.9639F}, Knot{0.3040F, 0.9645F}, Knot{0.3060F, 0.9651F},
    Knot{0.3080F, 0.9656F}, Knot{0.3100F, 0.9661F}, Knot{0.3120F, 0.9665F}, Knot{0.3140F, 0.9670F},
    Knot{0.3160F, 0.9676F}, Knot{0.3180F, 0.9682F}, Knot{0.3200F, 0.9688F}, Knot{0.3220F, 0.9695F},
    Knot{0.3240F, 0.9703F}, Knot{0.3260F, 0.9711F}, Knot{0.3280F, 0.9720F}, Knot{0.3300F, 0.9729F},
    Knot{0.3320F, 0.9738F}, Knot{0.3340F, 0.9746F}, Knot{0.3360F, 0.9755F}, Knot{0.3380F, 0.9762F},
    Knot{0.3400F, 0.9769F}, Knot{0.3420F, 0.9775F}, Knot{0.3440F, 0.9780F}, Knot{0.3460F, 0.9784F},
    Knot{0.3480F, 0.9788F}, Knot{0.3500F, 0.9790F}, Knot{0.3520F, 0.9792F}, Knot{0.3540F, 0.9793F},
    Knot{0.3560F, 0.9794F}, Knot{0.3580F, 0.9794F}, Knot{0.3600F, 0.9795F}, Knot{0.3620F, 0.9796F},
    Knot{0.3640F, 0.9797F}, Knot{0.3660F, 0.9798F}, Knot{0.3680F, 0.9799F}, Knot{0.3700F, 0.9799F},
    Knot{0.3720F, 0.9800F}, Knot{0.3740F, 0.9801F}, Knot{0.3760F, 0.9801F}, Knot{0.3780F, 0.9802F},
    Knot{0.3800F, 0.9803F}, Knot{0.3820F, 0.9804F}, Knot{0.3840F, 0.9807F}, Knot{0.3860F, 0.9811F},
    Knot{0.3880F, 0.9816F}, Knot{0.3900F, 0.9823F}, Knot{0.3920F, 0.9829F}, Knot{0.3940F, 0.9836F},
    Knot{0.3960F, 0.9843F}, Knot{0.3980F, 0.9849F}, Knot{0.4000F, 0.9854F}, Knot{0.4020F, 0.9859F},
    Knot{0.4040F, 0.9864F}, Knot{0.4060F, 0.9869F}, Knot{0.4080F, 0.9874F}, Knot{0.4100F, 0.9879F},
    Knot{0.4120F, 0.9884F}, Knot{0.4140F, 0.9889F}, Knot{0.4160F, 0.9894F}, Knot{0.4180F, 0.9899F},
    Knot{0.4200F, 0.9903F}, Knot{0.4220F, 0.9906F}, Knot{0.4240F, 0.9907F}, Knot{0.4260F, 0.9907F},
    Knot{0.4280F, 0.9906F}, Knot{0.4300F, 0.9904F}, Knot{0.4320F, 0.9902F}, Knot{0.4340F, 0.9900F},
    Knot{0.4360F, 0.9897F}, Knot{0.4380F, 0.9896F}, Knot{0.4400F, 0.9896F}, Knot{0.4420F, 0.9898F},
    Knot{0.4440F, 0.9899F}, Knot{0.4460F, 0.9900F}, Knot{0.4480F, 0.9902F}, Knot{0.4500F, 0.9904F},
    Knot{0.4520F, 0.9905F}, Knot{0.4540F, 0.9907F}, Knot{0.4560F, 0.9908F}, Knot{0.4580F, 0.9909F},
    Knot{0.4600F, 0.9910F}, Knot{0.4620F, 0.9911F}, Knot{0.4640F, 0.9913F}, Knot{0.4660F, 0.9914F},
    Knot{0.4680F, 0.9916F}, Knot{0.4700F, 0.9918F}, Knot{0.4720F, 0.9920F}, Knot{0.4740F, 0.9921F},
    Knot{0.4760F, 0.9922F}, Knot{0.4780F, 0.9922F}, Knot{0.4800F, 0.9920F}, Knot{0.4820F, 0.9918F},
    Knot{0.4840F, 0.9914F}, Knot{0.4860F, 0.9910F}, Knot{0.4880F, 0.9906F}, Knot{0.4900F, 0.9902F},
    Knot{0.4920F, 0.9898F}, Knot{0.4940F, 0.9894F}, Knot{0.4960F, 0.9890F}, Knot{0.4980F, 0.9887F},
    Knot{0.5000F, 0.9885F}, Knot{0.5020F, 0.9882F}, Knot{0.5040F, 0.9880F}, Knot{0.5060F, 0.9877F},
    Knot{0.5080F, 0.9874F}, Knot{0.5100F, 0.9871F}, Knot{0.5120F, 0.9867F}, Knot{0.5140F, 0.9864F},
    Knot{0.5160F, 0.9860F}, Knot{0.5180F, 0.9857F}, Knot{0.5200F, 0.9853F}, Knot{0.5220F, 0.9849F},
    Knot{0.5240F, 0.9846F}, Knot{0.5260F, 0.9843F}, Knot{0.5280F, 0.9841F}, Knot{0.5300F, 0.9837F},
    Knot{0.5320F, 0.9834F}, Knot{0.5340F, 0.9829F}, Knot{0.5360F, 0.9824F}, Knot{0.5380F, 0.9817F},
    Knot{0.5400F, 0.9810F}, Knot{0.5420F, 0.9802F}, Knot{0.5440F, 0.9795F}, Knot{0.5460F, 0.9789F},
    Knot{0.5480F, 0.9783F}, Knot{0.5500F, 0.9777F}, Knot{0.5520F, 0.9770F}, Knot{0.5540F, 0.9764F},
    Knot{0.5560F, 0.9757F}, Knot{0.5580F, 0.9749F}, Knot{0.5600F, 0.9741F}, Knot{0.5620F, 0.9731F},
    Knot{0.5640F, 0.9720F}, Knot{0.5660F, 0.9708F}, Knot{0.5680F, 0.9696F}, Knot{0.5700F, 0.9684F},
    Knot{0.5720F, 0.9673F}, Knot{0.5740F, 0.9662F}, Knot{0.5760F, 0.9652F}, Knot{0.5780F, 0.9643F},
    Knot{0.5800F, 0.9636F}, Knot{0.5820F, 0.9630F}, Knot{0.5840F, 0.9625F}, Knot{0.5860F, 0.9621F},
    Knot{0.5880F, 0.9618F}, Knot{0.5900F, 0.9615F}, Knot{0.5920F, 0.9612F}, Knot{0.5940F, 0.9608F},
    Knot{0.5960F, 0.9604F}, Knot{0.5980F, 0.9600F}, Knot{0.6000F, 0.9593F}, Knot{0.6020F, 0.9587F},
    Knot{0.6040F, 0.9580F}, Knot{0.6060F, 0.9573F}, Knot{0.6080F, 0.9566F}, Knot{0.6100F, 0.9559F},
    Knot{0.6120F, 0.9552F}, Knot{0.6140F, 0.9545F}, Knot{0.6160F, 0.9538F}, Knot{0.6180F, 0.9531F},
    Knot{0.6200F, 0.9524F},
};

/// Piecewise-linear lookup in a table with evenly spaced keys (constant time; the hot path runs
/// for every fish every tick). Keys outside the table take the end values.
float lookup(std::span<const Knot> table, float key) noexcept {
    const float first = table.front().key, last = table.back().key;
    if (key <= first) return table.front().value;
    if (key >= last) return table.back().value;
    const float position = (key - first) / (last - first) * static_cast<float>(table.size() - 1);
    const auto i = std::min(static_cast<std::size_t>(position), table.size() - 2);
    const float weight = position - static_cast<float>(i);
    return table[i].value + weight * (table[i + 1].value - table[i].value);
}

}  // namespace

BasinSpan basin_span(const World& world, float y) noexcept {
    if (!world.basin) return {0.0F, world.size.x};
    const float depth = std::clamp(y / world.size.y, 0.0F, 1.0F);
    return {world.size.x * lookup(left_wall, depth), world.size.x * lookup(right_wall, depth)};
}

float basin_floor(const World& world, float x) noexcept {
    if (!world.basin) return world.size.y;
    const float across = std::clamp(x / world.size.x, 0.0F, 1.0F);
    return world.size.y * std::min(1.0F, lookup(floor_line, across));
}

bool inside_basin(const World& world, Vec2 position, float margin) noexcept {
    if (position.y < margin || position.y > world.size.y - margin) return false;
    const auto span = basin_span(world, position.y);
    return position.x >= span.left + margin && position.x <= span.right - margin &&
           position.y <= basin_floor(world, position.x) - margin;
}

Vec2 confine_to_basin(const World& world, Vec2 position, float margin) noexcept {
    position.y = std::clamp(position.y, 0.0F, world.size.y);
    const auto span = basin_span(world, position.y);
    const float inset = std::min(margin, (span.right - span.left) * .5F);
    position.x = std::clamp(position.x, span.left + inset, span.right - inset);
    position.y = std::min(position.y, basin_floor(world, position.x) - (world.basin ? margin : 0.0F));
    position.y = std::max(position.y, 0.0F);
    return position;
}

Vec2 basin_waypoint(const World& world, Vec2 from, Vec2 to) noexcept {
    // A target inside the rock is simply confined by the caller: the school gathers along the wall.
    if (!world.basin || !inside_basin(world, to, 30.0F)) return to;
    bool clear = true;
    for (int i = 1; i <= 16 && clear; ++i) {
        clear = inside_basin(world, from + (to - from) * (static_cast<float>(i) / 16.0F), 30.0F);
    }
    if (clear) return to;
    float step = std::clamp(to.y - from.y, -900.0F, 900.0F);
    if (std::abs(step) < 300.0F) step = to.y < from.y ? -600.0F : 600.0F;
    const float y = std::clamp(from.y + step, 0.0F, world.size.y);
    const auto span = basin_span(world, y);
    return {(span.left + span.right) * 0.5F, y};
}

Vec2 basin_lair(const World& world, float depth) noexcept {
    const auto span = basin_span(world, world.size.y * depth);
    return {(span.left + span.right) * .5F, world.size.y * depth};
}

float basin_open_fraction(const World& world, float top, float bottom) noexcept {
    if (!world.basin) return 1.0F;
    // Fixed sampling grid and summation order keep the result identical on every toolchain.
    constexpr int rows = 160, columns = 400;
    int open = 0;
    for (int r = 0; r < rows; ++r) {
        const float y = world.size.y * (top + (bottom - top) * (static_cast<float>(r) + .5F) / rows);
        const auto span = basin_span(world, y);
        for (int c = 0; c < columns; ++c) {
            const float x = world.size.x * (static_cast<float>(c) + .5F) / columns;
            if (x >= span.left && x <= span.right && y <= basin_floor(world, x)) ++open;
        }
    }
    return static_cast<float>(open) / static_cast<float>(rows * columns);
}

}  // namespace abyss
