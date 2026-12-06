package bid.yuanlu.seedmap4xaero.client.mixin;

import java.util.Objects;

import org.jetbrains.annotations.Nullable;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

import bid.yuanlu.seedmap4xaero.client.configs.basic.ServerConfig;
import bid.yuanlu.seedmap4xaero.client.configs.datapack.DatapackImportsConfig;
import bid.yuanlu.seedmap4xaero.client.configs.structure.StructureDataConfig;
import bid.yuanlu.seedmap4xaero.client.datapack.DatapackStructures;
import bid.yuanlu.seedmap4xaero.client.nativeapi.Xsm;
import bid.yuanlu.seedmap4xaero.client.render.BiomeColorTable;
import net.minecraft.client.Minecraft;
import xaero.map.MapProcessor;
import xaero.map.world.MapWorld;

@Mixin(MapProcessor.class)
public class WorldSwitchMixin {

    @Unique
    private static final Logger xsm$LOGGER = LoggerFactory.getLogger("seedmap4xaero/WorldSwitchMixin");

    @Unique
    private String xsm$lastWorldId;


    @Shadow
    public String getCurrentWorldId() {
        return null;
    }

    @Shadow
    public MapWorld getMapWorld() {
        return null;
    }

    @Inject(method = "checkForWorldUpdate", at = @At("RETURN"))
    private void xsm$onCheckForWorldUpdate(CallbackInfo ci) {
        // currentWorldId 由 Xaero 处理线程 updateWorldSynced 才写入; 进世界首帧本钩子 RETURN
        // 时它仍是 null, 而 setMainValues 之后 mainWorld == 目标世界, 钩子不会再被调用
        // —— 必须用 mainId (连接时就已确定) 兜底, 否则整次世界激活被静默跳过。
        String currentId = getCurrentWorldId();
        if (currentId == null) {
            final MapWorld mapWorld = getMapWorld();
            if (mapWorld != null)
                currentId = mapWorld.getMainId();
        }
        if (Objects.equals(currentId, xsm$lastWorldId))
            return;
        // 本钩子还可能经 onServerLevelId (LevelMapProperties 网络包) 在 Netty 线程进入;
        // 激活体会清 GPU 纹理 (CellCache.clear 断言渲染线程), 非客户端线程必须派发回去。
        final Minecraft mc = Minecraft.getInstance();
        if (!mc.isSameThread()) {
            final String id = currentId;
            mc.execute(() -> xsm$applyWorldSwitch(id));
            return;
        }
        xsm$applyWorldSwitch(currentId);
    }

    /** 世界切换实际激活/清除 (渲染线程)。 */
    @Unique
    private void xsm$applyWorldSwitch(@Nullable String currentId) {
        if (Objects.equals(currentId, xsm$lastWorldId))
            return;
        // 本钩子在同世界内也会被多次调用 (出生点更新/level id 包/面板刷新), 只在真切换时打日志
        xsm$LOGGER.info("checkForWorldUpdate: switching {} -> {}", xsm$lastWorldId, currentId);
        xsm$lastWorldId = currentId;
        if (currentId != null) {
            ServerConfig.activate((MapProcessor) (Object) this);
            StructureDataConfig.activate((MapProcessor) (Object) this);
            DatapackImportsConfig.activate((MapProcessor) (Object) this);
            Xsm.setBiomeColorTable(BiomeColorTable.resolveProvider());
            DatapackStructures.reload();
        } else {
            ServerConfig.deactivate();
            StructureDataConfig.deactivate();
            DatapackImportsConfig.deactivate();
            DatapackStructures.clear();
        }
    }
}
