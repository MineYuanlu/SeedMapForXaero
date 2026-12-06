package bid.yuanlu.seedmap4xaero.client.compat;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.Map;
import java.util.Optional;
import java.util.function.Predicate;

import org.jetbrains.annotations.NotNull;

import net.minecraft.resources.Identifier;
import net.minecraft.server.packs.resources.Resource;
import net.minecraft.server.packs.resources.ResourceManager;

/**
 * ResourceManager / Resource 门面（mc/1.21.11 单版本分支，直接强类型调用）。
 *
 * <p>本分支由 loom-remap 把编译期引用重映射到 intermediary，运行时直调正确
 * 符号，无需 master(26.x) 反射版 {@code CompatResources} 的 Proxy 适配缝。
 * 1.21.11 与 26.x 的 ResourceManager 形态（编译期 mappings 层面）一致：
 * {@code listResources(String, Predicate<Identifier>)} /
 * {@code getResourceStack(Identifier)} / 父接口 {@code getResource}，
 * {@code Resource.openAsReader()} 同名 —— 差异只在 26.3 起 26.x 线把过滤参数
 * 换成自有 Selector 类型（master 反射版处理）与本线的方法名整体重映射。
 */
public final class CompatResources {

	private CompatResources() {
	}

	/** {@code rm.listResources(folder, filter)}：递归列出 folder 下资源（每 id 最高优先级层）。 */
	public static @NotNull Map<Identifier, Resource> listResources(
			@NotNull ResourceManager rm, @NotNull String folder, @NotNull Predicate<Identifier> filter) {
		return rm.listResources(folder, filter);
	}

	/** {@code rm.getResourceStack(id)}：全部包层（高优先级在前）；不可用返回空。 */
	public static @NotNull List<Resource> resourceStack(@NotNull ResourceManager rm, @NotNull Identifier id) {
		return rm.getResourceStack(id);
	}

	/** {@code rm.getResource(id)}：最高优先级层；缺失 → empty。 */
	public static @NotNull Optional<Resource> resource(@NotNull ResourceManager rm, @NotNull Identifier id) {
		return rm.getResource(id);
	}

	/** 读资源为 {@link BufferedReader}：优先 {@code openAsReader}，回退 {@code open} + UTF-8。 */
	public static @NotNull BufferedReader openReader(@NotNull Resource resource) throws IOException {
		try {
			return resource.openAsReader();
		} catch (IOException | UnsupportedOperationException e) {
			// openAsReader 实现缺失/不支持时回退字节流, 与 modern 反射版同语义
		}
		final InputStream in = resource.open();
		return new BufferedReader(new InputStreamReader(in, StandardCharsets.UTF_8));
	}
}
