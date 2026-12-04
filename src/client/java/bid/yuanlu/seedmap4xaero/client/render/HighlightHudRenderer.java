package bid.yuanlu.seedmap4xaero.client.render;

import org.joml.Matrix3x2f;
import org.joml.Vector3fc;

import net.fabricmc.fabric.api.client.rendering.v1.hud.HudElementRegistry;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.render.TextureSetup;
import net.minecraft.client.resources.language.I18n;
import net.minecraft.resources.Identifier;
import net.minecraft.world.phys.Vec3;

import bid.yuanlu.seedmap4xaero.client.accessor.GameRendererAccessor;
import bid.yuanlu.seedmap4xaero.client.compat.CompatTextures;
import bid.yuanlu.seedmap4xaero.client.structure.CustomStructureIcons;
import bid.yuanlu.seedmap4xaero.client.structure.HighlightedStructures;
import bid.yuanlu.seedmap4xaero.client.structure.StructureInfo;
import bid.yuanlu.seedmap4xaero.client.structure.StructureType;

/**
 * 结构高亮的 HUD 图标: 在屏幕 GUI 阶段 (InGameHud 末尾) 绘制永远可见的半透明
 * 结构图标 (复用 structures.png), 锚定在玩家视线高度 (水平位置恒定), 下方显示距离数字。
 * <p>
 * 与世界光柱 ({@link HighlightWorldRenderer}) 并存互不干扰: 光柱贯穿建筑高度标明
 * "结构在哪", 图标让玩家不看向光柱方向时也能察觉高亮存在。只画水平距离 (结构无 Y),
 * 目标在相机背后 (水平朝向点积) 或超 {@link #MAX_RENDER_DISTANCE} 时隐藏; 打开地图时
 * GuiMap.shouldSkipWorldRender 世界不渲染但 HUD 仍触发, 地图覆盖其上, 无冲突。
 */
public final class HighlightHudRenderer {

    /** 图标边长 (GUI px)。 */
    static final int ICON_SIZE = 16;
    /** 半透明 (50% alpha) 白色。 */
    static final int ICON_ALPHA = 0x80FFFFFF;
    /** 精灵图单格宽度 (px): structures.png 每图标 20px, 与地图 overlay 一致。 */
    static final int SOURCE_CELL = 20;
    /** 距离上限 (水平格数): 超出隐藏, 避免远处图标群聚遮挡屏幕。 */
    static final double MAX_RENDER_DISTANCE = 512.0;

    private static boolean registered;

    /** 上一帧实际绘制的高亮图标数 (E2E gametest 断言背后隐藏逻辑用)。 */
    public static volatile int lastFrameHighlightBlits;

    private HighlightHudRenderer() {
    }

    public static void register() {
        if (registered)
            return;
        registered = true;
        HudElementRegistry.addLast(
                Identifier.fromNamespaceAndPath("seed-map-for-xaero", "structure_highlights"),
                (graphics, deltaTracker) -> render(graphics));
    }

    /** 每帧在 HUD 末尾绘制全部可见高亮图标 + 距离文字。 */
    private static void render(GuiGraphicsExtractor graphics) {
        lastFrameHighlightBlits = 0;
        final Minecraft mc = Minecraft.getInstance();
        final var level = mc.level;
        if (level == null || mc.gameRenderer == null)
            return;
        final var highlights = HighlightedStructures.all();
        if (highlights.isEmpty())
            return;

        final var dim = level.dimension();
        final var camera = ((GameRendererAccessor) mc.gameRenderer).xsm$mainCamera();
        final var cam = camera.position();
        final var forward = camera.forwardVector();
        final int guiW = graphics.guiWidth();
        final int guiH = graphics.guiHeight();

        //? if >=26.1 {
        final var guiRenderState = ((GameRendererAccessor) mc.gameRenderer).xsm$gameRenderState().guiRenderState;
        //?} else {
        /*final var guiRenderState = ((GameRendererAccessor) mc.gameRenderer).xsm$guiRenderState();
        *///?}
        // 新开一层 stratum: addBlitToCurrentLayer 只挂到 current, 保证本层图标在其它
        // HUD 元素之上 (与 StructureOverlayMixin 同模式)。
        guiRenderState.nextStratum();
        final TextureSetup setup = CompatTextures.singleTexture(
                mc.getTextureManager().getTexture(StructureType.STRUCTURES_TEXTURE));
        // 数据包自定义结构的动态 sheet (与地图叠加/面板同源)
        CustomStructureIcons.ensureLoaded();
        final var customTex = CustomStructureIcons.texture();
        final TextureSetup customSetup = customTex != null
                ? CompatTextures.singleTexture(customTex)
                : null;
        final Matrix3x2f basePose = new Matrix3x2f(graphics.pose());
        final int half = ICON_SIZE / 2;

        for (var key : highlights) {
            if (!dim.equals(key.dim()))
                continue;
            final double bx = key.blockX() + 0.5;
            final double bz = key.blockZ() + 0.5;
            final double dist = Math.hypot(bx - cam.x, bz - cam.z);
            if (dist > MAX_RENDER_DISTANCE)
                continue;
            if (isBehind(cam.x, cam.z, forward, bx, bz))
                continue;
            final Vec3 ndc = mc.gameRenderer.projectPointToScreen(new Vec3(bx, cam.y, bz));
            final float[] s = ndcToScreen(ndc, guiW, guiH);
            if (s == null)
                continue;
            final float sx = s[0];
            final float sy = s[1];

            // 自定义结构走动态 sheet; 未就绪回退原版 slot 0
            final boolean custom = key.type().isCustom() && customSetup != null;
            final float[] uv = spriteUv(key.type(), key.variant());
            final TextureSetup iconSetup = custom ? customSetup : setup;
            // 浮点屏幕坐标经 pose 承载 → 亚像素平滑移动 (整数截断会让移动时每帧跳格)
            final Matrix3x2f pose = new Matrix3x2f(basePose).translate(sx, sy);
            CompatTextures.blitIcon(guiRenderState, iconSetup, pose,
                    -half, -half, half, half, uv[0], uv[1], 0.0F, 1.0F, ICON_ALPHA);
            lastFrameHighlightBlits++;

            // 文字 API 只收 int, 就近取整 (图标平滑, 文字偶尔 1px 漂移可接受)
            final int tx = Math.round(sx);
            final int ty = Math.round(sy);
            final String str = I18n.get("xsm.highlight.distance", String.format("%.0f", dist));
            graphics.text(mc.font, str, tx - mc.font.width(str) / 2, ty + half + 2,
                    0xFFFFFFFF, true);
        }
    }

    /**
     * 目标是否在相机背后：用相机水平朝向与目标偏移的点积判定，不依赖 NDC z。
     * 26.2/26.3 用 reversed-Z，且 NDC z 符号随 GL_ARB_clip_control 支持情况变化，
     * z 无法稳定区分前后。
     */
    static boolean isBehind(double camX, double camZ, Vector3fc forward, double bx, double bz) {
        return (bx - camX) * forward.x() + (bz - camZ) * forward.z() <= 0.0;
    }

    /**
     * NDC → 屏幕坐标 (亚像素浮点)。仅做坐标映射，不做前后/深度裁剪
     * （前后由 {@link #isBehind} 在调用前判定）；非有限值返回 null。
     */
    static float[] ndcToScreen(Vec3 ndc, int guiW, int guiH) {
        if (!Double.isFinite(ndc.x) || !Double.isFinite(ndc.y) || !Double.isFinite(ndc.z))
            return null;
        float sx = (float) ((ndc.x + 1.0) * 0.5 * guiW);
        float sy = (float) ((1.0 - ndc.y) * 0.5 * guiH);
        return new float[] { sx, sy };
    }

    /** 结构类型 + 变种 → 精灵图归一化 UV 区间 (源贴图每格 {@value #SOURCE_CELL}px;
     * 自定义结构用动态 sheet 宽度)。 */
    static float[] spriteUv(StructureInfo type, int variant) {
        final int idx = type.getSpriteIndex(variant);
        final float sheetW = type.isCustom() && CustomStructureIcons.sheetWidth() > 0
                ? CustomStructureIcons.sheetWidth() : StructureType.SPRITESHEET_WIDTH;
        final float u0 = (float) (idx * SOURCE_CELL) / sheetW;
        final float u1 = u0 + (float) SOURCE_CELL / sheetW;
        return new float[] { u0, u1 };
    }
}
