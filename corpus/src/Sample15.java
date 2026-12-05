public class Sample15 {
    private final int value = 15;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample15().add(1));
    }
}
